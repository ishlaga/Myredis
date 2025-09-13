/**
 * REDIS DATA STORAGE IMPLEMENTATION
 * =================================
 * This file implements the RedisStore singleton class that manages
 * all Redis data in memory with thread safety and persistence.
 * 
 * KEY FEATURES:
 * - Thread-safe singleton pattern with double-checked locking
 * - Reader-writer locks for optimal concurrent access
 * - Lazy expiration (keys removed when accessed)
 * - JSON-based persistence to disk
 * - Support for both key-value pairs and lists
 */

#include <fstream>      // For file I/O operations (dump/restore)
#include <filesystem>   // For cross-platform path handling
#include "redisstore.h"

/**
 * STATIC MEMBER INITIALIZATION
 * ============================
 * These static members are shared across all instances (but there's only one)
 */

// Singleton instance pointer (initially null)
RedisStore* RedisStore::_Instance = nullptr;

// Mutex to protect singleton instance creation (thread safety)
std::mutex RedisStore::_Instancemutex;

// Main data storage: key -> {value, expiry_time}
RedisStore::data_type RedisStore::data;

// List storage: key -> deque of strings
RedisStore::list_type RedisStore::list_data;

/**
 * SINGLETON INSTANCE ACCESS
 * ========================
 * Thread-safe singleton creation using double-checked locking pattern.
 * 
 * DOUBLE-CHECKED LOCKING EXPLANATION:
 * 1. First check: Fast path - if instance exists, return immediately
 * 2. Lock: Only one thread can create instance at a time
 * 3. Second check: Another thread might have created it while we waited
 * 4. Create: Only create if still null after acquiring lock
 * 
 * This avoids expensive locking on every access while ensuring thread safety.
 */
RedisStore& RedisStore::getInstance() {

    // First check (fast path) - no locking needed
    if (_Instance == nullptr) {
        
        // Acquire lock for thread-safe creation
        std::lock_guard<std::mutex> lock(_Instancemutex);
        
        // Second check - another thread might have created it
        if (_Instance == nullptr) {
            _Instance = new RedisStore();
        }
    }
    
    return *_Instance;
}

/**
 * SINGLETON CLEANUP
 * ================
 * Safely destroy the singleton instance and clean up all data.
 * Uses double-checked locking for thread safety.
 */
void RedisStore::delInstance() {
    
    if (_Instance != nullptr) {
        std::lock_guard<std::mutex> lock(_Instancemutex);
        
        // Double-check after acquiring lock
        if (_Instance != nullptr) {
            _Instance->clear();    // Clear all data first
            delete _Instance;       // Delete the instance
            _Instance = nullptr;    // Reset pointer
        }
    }
}

/**
 * CLEAR ALL DATA
 * ==============
 * Remove all key-value pairs and lists from memory.
 * Uses separate locks for each data structure to minimize contention.
 */
void RedisStore::clear() {

    // Clear key-value data with exclusive lock
    {
        std::unique_lock<std::shared_mutex> lock(_datamutex);
        data.clear();
    }
    
    // Clear list data with exclusive lock
    {
        std::unique_lock<std::shared_mutex> lock(_listmutex);
        list_data.clear();
    }
}

/**
 * STORE KEY-VALUE PAIR
 * ====================
 * Implements Redis SET command functionality.
 * Stores a key-value pair with optional expiration time.
 * 
 * @param key - The key to store
 * @param value - The value to associate with the key
 * @param expiry_epoch - When this value expires (LONG_MAX = never expires)
 */
void RedisStore::set(const std::string& key, const std::string& value, const std::time_t expiry_epoch) {
    // Exclusive lock for writing
    std::unique_lock<std::shared_mutex> lock(_datamutex);
    
    // Store the key-value pair with expiration
    data[key] = {value, expiry_epoch};
}

/**
 * GET CURRENT TIME AS UNIX EPOCH
 * =============================
 * Helper function to get current time as UNIX timestamp.
 * Used for expiration checking.
 * 
 * @return Current time as UNIX epoch (seconds since Jan 1, 1970)
 */
static std::time_t now_epoch() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::system_clock::to_time_t(now);
}

/**
 * RETRIEVE VALUE FOR KEY
 * =====================
 * Implements Redis GET command functionality.
 * 
 * EXPIRATION HANDLING:
 * - Uses lazy expiration (keys removed when accessed, not proactively)
 * - Two-phase approach to avoid deadlock:
 *   1. Check expiration with read lock
 *   2. Remove expired key with write lock (if needed)
 * 
 * @param key - The key to look up
 * @param value - Output parameter for the value (if found)
 * @return true if key exists and not expired, false otherwise
 */
bool RedisStore::get(const std::string& key, std::string& value) const {

    bool remove_key = false;
    
    // Phase 1: Check if key exists and is not expired (read lock)
    {
        std::shared_lock<std::shared_mutex> lock(_datamutex);
        auto it = data.find(key);
        
        if (it != data.end()) {
            // Key exists - check if it's expired
            if (it->second.expiry_epoch > now_epoch()) {
                // Not expired - return the value
                value = it->second.val;
                return true;
            } else {
                // Key expired - mark for removal
                remove_key = true;
                // Note: Cannot upgrade to unique lock here as it could
                // cause deadlock with another get() call
            }
        }
    }
    
    // Phase 2: Remove expired key (write lock)
    if (remove_key) {
        std::unique_lock<std::shared_mutex> lock(_datamutex);
        data.erase(key);
    }
    
    return false;
}

/**
 * CHECK IF KEY EXISTS
 * ===================
 * Implements Redis EXISTS command functionality.
 * Checks both key-value storage and list storage.
 * 
 * @param key - The key to check
 * @return true if key exists in any storage, false otherwise
 */
bool RedisStore::exists(const std::string& key) const {

    static std::string temp;  // Reuse static string to avoid allocations
    
    // Check key-value storage (this handles expiration automatically)
    bool in_data = get(key, temp);
    
    // Check list storage
    bool in_list_data = false;
    {
        std::shared_lock<std::shared_mutex> lock(_listmutex);
        auto it = list_data.find(key);
        if (it != list_data.end()) {
            in_list_data = true;
        }
    }
    
    return in_data || in_list_data;
}

/**
 * REMOVE KEY FROM STORAGE
 * =======================
 * Implements Redis DEL command functionality.
 * Removes key from both key-value and list storage.
 * 
 * @param key - The key to remove
 * @return 1 if key was removed, 0 if key didn't exist
 */
int RedisStore::erase(const std::string& key) {
    
    // Try to remove from key-value storage first
    std::unique_lock<std::shared_mutex> lockdata(_datamutex);
    int in_data = data.erase(key);
    if (in_data) {
        return in_data;  // Key found and removed
    }
    
    // Try to remove from list storage
    std::unique_lock<std::shared_mutex> locklist(_listmutex);
    int in_list_data = list_data.erase(key);
    if (in_list_data) {
        return in_list_data;  // Key found and removed
    }
    
    return 0;  // Key not found in either storage
}

/**
 * INCREMENT/DECREMENT NUMERIC VALUE
 * =================================
 * Implements Redis INCR/DECR command functionality.
 * 
 * BEHAVIOR:
 * - If key exists and value is numeric: increment/decrement by 1
 * - If key doesn't exist: create with value 1 or -1
 * - If value is not numeric: throws exception
 * 
 * @param key - The key to modify
 * @param reverse - true for decrement (DECR), false for increment (INCR)
 * @return New numeric value after increment/decrement
 */
int RedisStore::incr(const std::string& key, bool reverse) {
    std::unique_lock<std::shared_mutex> lock(_datamutex);
    
    auto it = data.find(key);
    
    if (it != data.end() && it->second.expiry_epoch > now_epoch()) {
        // Key exists and not expired - increment/decrement existing value
        
        int64_t int_val;
        try {
            // Convert string to integer
            int_val = std::stoll(it->second.val);
        } catch (const std::exception& e) {
            // Value is not numeric - rethrow exception
            throw e;
        }
        
        // Calculate new value
        int delta = reverse ? -1 : 1;
        std::string str_val = std::to_string(int_val + delta);
        
        // Update the value
        it->second.val = str_val;
        
        return int_val + delta;
        
    } else {
        // Key doesn't exist or expired - create new key
        data[key] = {reverse ? "-1" : "1", LONG_MAX};  // Never expires
        return reverse ? -1 : 1;
    }

    // This should never be reached
    return -1;
}

/**
 * PUSH VALUES TO LIST
 * ===================
 * Implements Redis LPUSH/RPUSH command functionality.
 * 
 * REDIS LIST BEHAVIOR:
 * - LPUSH adds to head (left side) of list
 * - RPUSH adds to tail (right side) of list
 * - If key doesn't exist, creates new list
 * 
 * @param key - The list key
 * @param vals - Vector of values to push
 * @param reverse - false for LPUSH (left), true for RPUSH (right)
 * @return New length of the list after pushing
 */
int RedisStore::lpush(const std::string& key, const std::vector<std::string>& vals, bool reverse) {

    std::unique_lock<std::shared_mutex> lock(_listmutex);

    // Ensure the key exists in list_data
    auto it = list_data.find(key);
    if (it == list_data.end()) {
        // Create empty list for this key
        list_data[key] = {};
    }

    // Push each value to the list
    for (auto val : vals) {
        if (reverse) {
            // RPUSH: add to tail (right side)
            list_data[key].push_back(val);
        } else {
            // LPUSH: add to head (left side)
            list_data[key].push_front(val);
        }
    }

    return list_data[key].size();
}

/**
 * GET RANGE OF VALUES FROM LIST
 * =============================
 * Implements Redis LRANGE command functionality.
 * 
 * REDIS LRANGE BEHAVIOR:
 * - Negative indices count from end (-1 = last element)
 * - Out of range indices are clamped to list bounds
 * - If key doesn't exist, returns empty array
 * 
 * @param key - The list key
 * @param start - Start index (inclusive)
 * @param end - End index (inclusive)
 * @return Vector of values in the specified range
 */
std::vector<std::string> RedisStore::lrange(const std::string& key, int start, int end) {
    std::shared_lock<std::shared_mutex> lock(_listmutex);
    
    auto it = list_data.find(key);
    if (it == list_data.end()) {
        // Key doesn't exist - return empty array
        return {};
    }

    // Handle negative indices (count from end)
    if (start < 0) {
        start = it->second.size() + start;
        if (start < 0) {
            // Start index is out of bounds
            return {};
        }
    }
    
    if (end < 0) {
        end = it->second.size() + end;
        if (end < 0) {
            // End index is out of bounds
            return {};
        }
    }
    
    // Clamp end index to list size
    if (end >= it->second.size()) {
        end = it->second.size() - 1;
    }
    
    // Check if range is valid
    if (start > end) {
        return {};
    }
    
    // Extract the range
    std::vector<std::string> res;
    for (int i = start; i <= end && i < it->second.size(); i++) {
        res.push_back(it->second[i]);
    }
    
    return res;
}

/**
 * JSON SERIALIZATION HELPERS
 * ==========================
 * These functions enable JSON serialization/deserialization of ValueEntry.
 * Required by nlohmann/json library for custom types.
 */

/**
 * Convert ValueEntry to JSON
 * @param j - JSON object to populate
 * @param v - ValueEntry to serialize
 */
void to_json(nlohmann::json& j, const ValueEntry& v) {
    j = nlohmann::json{{"val", v.val}, {"expiry_epoch", v.expiry_epoch}};
}

/**
 * Convert JSON to ValueEntry
 * @param j - JSON object to read from
 * @param v - ValueEntry to populate
 */
void from_json(const nlohmann::json& j, ValueEntry& v) {
    j.at("val").get_to(v.val);
    j.at("expiry_epoch").get_to(v.expiry_epoch);
}

/**
 * SAVE STATE TO DISK
 * =================
 * Implements Redis SAVE command functionality.
 * Serializes all data to JSON and writes to state.json file.
 * 
 * THREAD SAFETY:
 * - Uses read locks to allow concurrent reads while saving
 * - Other operations can continue during save
 * 
 * @return true if save successful, false on error
 */
bool RedisStore::dump() {

    try {
        nlohmann::json json;  // JSON object to hold all data
        
        // Acquire read locks to snapshot current state
        {
            std::shared_lock<std::shared_mutex> lockdata(_datamutex);
            std::shared_lock<std::shared_mutex> locklist(_listmutex);

            // Copy data to JSON (read locks allow concurrent access)
            json["data"] = data;
            json["list_data"] = list_data;
        }
        
        // Write to file (outside of locks for better performance)
        std::filesystem::path current_path = std::filesystem::current_path();
        std::filesystem::path state = current_path / STATEFILE;
        
        std::ofstream outputFile(state);
        outputFile << json.dump(4) << std::endl;  // Pretty-print with 4-space indent
        
    } catch (const std::exception& e) {
        // Save failed - could log error here
        return false;
    }
    
    return true;
}

/**
 * RESTORE STATE FROM DISK
 * =======================
 * Loads previous state from state.json file.
 * Used during server startup to restore data after restart.
 * 
 * THREAD SAFETY:
 * - Uses write locks to ensure exclusive access during restore
 * - No other operations can interfere with restore
 * 
 * @return true if restore successful, false on error/file not found
 */
bool RedisStore::restore() {

    try {
        // Acquire write locks for exclusive access
        std::unique_lock<std::shared_mutex> lockdata(_datamutex);
        std::unique_lock<std::shared_mutex> locklist(_listmutex);

        // Construct path to state file
        std::filesystem::path current_path = std::filesystem::current_path();
        std::filesystem::path state = current_path / STATEFILE;

        // Read and parse JSON file
        std::ifstream inputFile(state);
        nlohmann::json json = nlohmann::json::parse(inputFile);
        
        // Restore key-value data
        auto it_data = json.find("data");
        if (it_data != json.end()) {
            data = it_data.value();
        } else {
            throw RedisServerError("Could not find data map");
        }
        
        // Restore list data
        auto it_list_data = json.find("list_data");
        if (it_list_data != json.end()) {
            list_data = it_list_data.value();
        } else {
            throw RedisServerError("Could not find list_data map");
        }

    } catch (const std::exception& e) {
        // Restore failed - could log error here
        return false;
    }
    
    return true;
}
