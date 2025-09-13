/**
 * REDIS DATA STORAGE ENGINE
 * =========================
 * This is the core data storage for the Redis implementation.
 * 
 * DESIGN PATTERNS USED:
 * - Singleton Pattern: Only one RedisStore instance exists
 * - Thread Safety: Uses read/write mutexes for concurrent access
 * - Persistence: Can save/restore state to/from JSON files
 * 
 * DATA STRUCTURES:
 * - data: Hash map for key-value pairs with expiration (SET/GET commands)
 * - list_data: Hash map for lists (LPUSH/LRANGE commands)
 * 
 * THREAD SAFETY:
 * Uses shared_mutex (reader-writer locks):
 * - Multiple threads can read simultaneously
 * - Only one thread can write at a time
 * - Separate mutexes for data and list_data for better concurrency
 * 
 * EXPIRATION:
 * Values can have expiration times (UNIX epoch timestamps)
 * Expired keys are lazily removed when accessed
 */

#include "common.h"
#include <shared_mutex>      // For reader-writer locks
#include <deque>             // For list storage (LPUSH/RPUSH operations)
#include <nlohmann/json.hpp> // For JSON serialization/persistence

// File name for state persistence
#define STATEFILE "state.json"

/**
 * VALUE ENTRY WITH EXPIRATION
 * ===========================
 * Each key-value pair stores both the value and when it expires.
 * This supports Redis TTL (Time To Live) functionality.
 */
struct ValueEntry {
    std::string val;           // The actual value
    std::time_t expiry_epoch;  // When this value expires (UNIX timestamp)
                               // LONG_MAX means never expires
};

/**
 * REDIS DATA STORE - SINGLETON CLASS
 * ==================================
 * This class manages all Redis data in memory.
 * 
 * SINGLETON PATTERN:
 * - Only one instance can exist (enforced by private constructor)
 * - Thread-safe instance creation using double-checked locking
 * - Global access via getInstance()
 * 
 * MEMORY LAYOUT:
 * - data: map<string, ValueEntry> for key-value storage
 * - list_data: map<string, deque<string>> for list storage
 */
class RedisStore {

    // Type aliases for cleaner code
    typedef std::unordered_map<std::string, ValueEntry> data_type; 
    typedef std::unordered_map<std::string, std::deque<std::string>> list_type;

    public:

    /**
     * SINGLETON ACCESS
     * ===============
     * Get the single global instance of RedisStore.
     * Thread-safe creation using double-checked locking pattern.
     * 
     * @return Reference to the singleton instance
     */
    static RedisStore& getInstance();

    /**
     * SINGLETON CLEANUP
     * ================
     * Destroy the singleton instance and clean up all data.
     * Should be called before program exit.
     */
    static void delInstance();

    /**
     * KEY-VALUE OPERATIONS (SET/GET/etc.)
     * ===================================
     */
    
    /**
     * Store a key-value pair with optional expiration.
     * Implements Redis SET command functionality.
     * 
     * @param key - The key to store
     * @param value - The value to associate with the key
     * @param expiry_epoch - When this value expires (default: never)
     */
    void set(const std::string& key, const std::string& value, const std::time_t expiry_epoch = LONG_MAX);
    
    /**
     * Retrieve value for a key.
     * Implements Redis GET command functionality.
     * 
     * EXPIRATION HANDLING:
     * - If key exists and not expired: returns value
     * - If key expired: removes key and returns false
     * - If key doesn't exist: returns false
     * 
     * @param key - The key to look up
     * @param value - Output parameter for the value (if found)
     * @return true if key exists and not expired, false otherwise
     */
    bool get(const std::string& key, std::string& value) const;

    /**
     * Check if a key exists in either data or list_data.
     * Implements Redis EXISTS command functionality.
     * 
     * @param key - The key to check
     * @return true if key exists in any storage
     */
    bool exists(const std::string& key) const;

    /**
     * Remove a key from storage.
     * Implements Redis DEL command functionality.
     * 
     * @param key - The key to remove
     * @return 1 if key was removed, 0 if key didn't exist
     */
    int erase(const std::string& key);

    /**
     * Increment/decrement a numeric value.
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
    int incr(const std::string& key, bool reverse = false);

    /**
     * LIST OPERATIONS (LPUSH/LRANGE/etc.)
     * ===================================
     */
    
    /**
     * Push values to a list from left or right.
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
    int lpush(const std::string& key, const std::vector<std::string>& vals, bool reverse = false);

    /**
     * Get a range of values from a list.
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
    std::vector<std::string> lrange(const std::string& key, int start, int end);

    /**
     * PERSISTENCE OPERATIONS
     * =====================
     */
    
    /**
     * Save current state to disk as JSON.
     * Creates state.json file with all data and list_data.
     * 
     * @return true if save successful, false on error
     */
    bool dump();

    /**
     * Load previous state from disk.
     * Reads state.json and restores data and list_data.
     * 
     * @return true if restore successful, false on error/file not found
     */
    bool restore();

    /**
     * Clear all data from memory.
     * Removes all key-value pairs and lists.
     */
    void clear();

    // Prevent copying of singleton
    RedisStore(const RedisStore&) = delete;
    RedisStore& operator=(const RedisStore&) = delete;

    private:

    /**
     * STATIC DATA MEMBERS
     * ==================
     * These are shared across all instances (but there's only one instance)
     */
    
    // Main key-value storage (SET/GET operations)
    static data_type data;
    
    // List storage (LPUSH/LRANGE operations)  
    static list_type list_data;

    /**
     * NOTE: Potential Issue
     * ====================
     * The comment mentions that there should be rules between set() and lpush()
     * when using the same key, but this isn't implemented. In real Redis:
     * - SET key "value" creates a string
     * - LPUSH key "item" on the same key would give a type error
     * 
     * This implementation allows both, which could cause confusion.
     * Better to use different keys for different data types.
     */

    /**
     * SINGLETON IMPLEMENTATION
     * =======================
     */
    
    // Private constructor - only getInstance() can create instances
    RedisStore() {}
    ~RedisStore() {}

    // The single instance pointer
    static RedisStore* _Instance;
    
    // Mutex to protect instance creation (for thread safety)
    static std::mutex _Instancemutex;

    /**
     * THREAD SYNCHRONIZATION
     * =====================
     * Separate mutexes for better concurrency:
     * - _datamutex: protects the data map (key-value storage)
     * - _listmutex: protects the list_data map (list storage)
     * 
     * Using shared_mutex (reader-writer locks):
     * - shared_lock: multiple readers can access simultaneously
     * - unique_lock: exclusive access for writers
     */
    mutable std::shared_mutex _datamutex; 
    mutable std::shared_mutex _listmutex; 
};
