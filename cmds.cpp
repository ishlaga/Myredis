/**
 * REDIS COMMAND IMPLEMENTATIONS
 * =============================
 * This file implements all Redis commands supported by this server.
 * 
 * COMMAND PROCESSING PATTERN:
 * 1. Validate command name and argument count
 * 2. Parse arguments (convert strings to appropriate types)
 * 3. Call RedisStore methods to perform operations
 * 4. Return appropriate RObject response
 * 
 * ERROR HANDLING:
 * - Syntax errors: Wrong number of arguments
 * - Type errors: Non-numeric values where numbers expected
 * - Range errors: Values outside valid ranges
 * - All errors return Error RObject with descriptive message
 */

#include "cmds.h"
#include "redisstore.h"

/**
 * COMMAND DISPATCH TABLE
 * =====================
 * Maps command names to their implementation functions.
 * Used by get_redis_func() to route commands to handlers.
 */
std::unordered_map<std::string, redis_func_type> cmd_map = {
    {"ping",    redis_ping},    // PING - test connectivity
    {"echo",    redis_echo},    // ECHO - echo message back
    {"set",     redis_set},     // SET - store key-value pair
    {"get",     redis_get},     // GET - retrieve value
    {"exists",  redis_exists},  // EXISTS - check key existence
    {"del",     redis_del},     // DEL - delete keys
    {"incr",    redis_incr},    // INCR - increment numeric value
    {"decr",    redis_decr},    // DECR - decrement numeric value
    {"lpush",   redis_lpush},   // LPUSH - push to left of list
    {"rpush",   redis_rpush},   // RPUSH - push to right of list
    {"lrange",  redis_lrange},  // LRANGE - get list range
    {"save",    redis_save},    // SAVE - persist to disk
    {"config",  redis_config},  // CONFIG - configuration management
};

/**
 * COMMAND DISPATCHER
 * ==================
 * Maps command names to their implementation functions.
 * 
 * @param cmd_name - The command name (case-insensitive)
 * @return Function pointer to command implementation
 * @throws RedisServerError if command not found
 */
redis_func_type get_redis_func(const std::string& cmd_name) {

    auto it = cmd_map.find(cmd_name);
    if (it != cmd_map.end()) {  // Fixed: was checking != nullptr
        return it->second;
    }
    
    // Command not found - this should not happen in normal operation
    throw RedisServerError(cmd_name + " not found!");
}

/**
 * PING COMMAND IMPLEMENTATION
 * ===========================
 * Redis PING command - tests server connectivity.
 * 
 * SYNTAX:
 * - PING -> returns "PONG"
 * - PING <message> -> returns <message> as bulk string
 * 
 * @param req - Command vector ["ping"] or ["ping", "message"]
 * @return SimpleString("PONG") or BulkString(message)
 */
cmd_ret_type redis_ping(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "ping") {
        throw RedisServerError("Bad input");
    }

    // Check argument count
    if (req.size() > 2) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'ping' command");
    }
    
    if (req.size() == 1) {
        // No arguments - return simple "PONG"
        return std::make_unique<redis::SimpleString>("PONG");
    }

    // One argument - return it as bulk string
    return std::make_unique<redis::BulkString>(req[1]);
}

/**
 * ECHO COMMAND IMPLEMENTATION
 * ===========================
 * Redis ECHO command - echoes back the provided message.
 * 
 * SYNTAX: ECHO <message>
 * 
 * @param req - Command vector ["echo", "message"]
 * @return SimpleString containing the message
 */
cmd_ret_type redis_echo(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "echo") {
        throw RedisServerError("Bad input");
    }

    // Must have exactly one argument (the message)
    if (req.size() != 2) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'echo' command");
    }
    
    return std::make_unique<redis::SimpleString>(req[1]);
}

/**
 * SET COMMAND IMPLEMENTATION
 * ==========================
 * Redis SET command - stores a key-value pair with optional expiration.
 * 
 * SYNTAX: SET <key> <value> [EX seconds|PX milliseconds|EXAT timestamp|PXAT milliseconds-timestamp]
 * 
 * EXPIRATION OPTIONS:
 * - EX seconds: Expire after N seconds from now
 * - PX milliseconds: Expire after N milliseconds from now  
 * - EXAT timestamp: Expire at specific UNIX timestamp (seconds)
 * - PXAT timestamp: Expire at specific UNIX timestamp (milliseconds)
 * 
 * @param req - Command vector with key, value, and optional expiration
 * @return SimpleString("OK") on success, Error on failure
 */
cmd_ret_type redis_set(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "set") {
        throw RedisServerError("Bad input");
    }

    // Default: never expires
    std::time_t expiry_epoch = LONG_MAX;
    int i = 3;  // Start parsing after "SET key value"
    
    // Must have at least key and value
    if (req.size() < 3) {
        goto syntax_error;
    }

    // Parse optional expiration arguments
    while(i < req.size()) {
        if (to_lower(req[i]) == "ex") {
            // EX seconds - expire after N seconds from now
            i++;
            if (i >= req.size()) {
                goto syntax_error;
            }
            
            std::time_t expiry_from_now;
            try {
                expiry_from_now = std::stol(req[i]);
            } catch (const std::exception& e) {
                goto out_of_range;
            }
            
            // Calculate expiration time
            auto now = std::chrono::system_clock::now();
            auto expiry = now + std::chrono::seconds(expiry_from_now);
            expiry_epoch = std::chrono::system_clock::to_time_t(expiry);

        } else if (to_lower(req[i]) == "px") {
            // PX milliseconds - expire after N milliseconds from now
            i++;
            if (i >= req.size()) {
                goto syntax_error;
            }
            
            std::time_t expiry_from_now;
            try {
                expiry_from_now = std::stol(req[i]) / 1000;  // Convert ms to seconds
            } catch (const std::exception& e) {
                goto out_of_range;
            }
            
            // Calculate expiration time
            auto now = std::chrono::system_clock::now();
            auto expiry = now + std::chrono::seconds(expiry_from_now);
            expiry_epoch = std::chrono::system_clock::to_time_t(expiry);

        } else if (to_lower(req[i]) == "exat") {
            // EXAT timestamp - expire at specific UNIX timestamp (seconds)
            i++;
            if (i >= req.size()) {
                goto syntax_error;
            }
            
            try {
                expiry_epoch = std::stol(req[i]);
            } catch (const std::exception& e) {
                goto out_of_range;
            }
            
        } else if (to_lower(req[i]) == "pxat") {
            // PXAT timestamp - expire at specific UNIX timestamp (milliseconds)
            i++;
            if (i >= req.size()) {
                goto syntax_error;
            }
            
            try {
                expiry_epoch = std::stol(req[i]) / 1000;  // Convert ms to seconds
            } catch (const std::exception& e) {
                goto out_of_range;
            }
            
        } else {
            // Unknown option
            goto syntax_error;
        }
        ++i;
    }

    // Store the key-value pair with expiration
    RedisStore::getInstance().set(req[1], req[2], expiry_epoch);
    return std::make_unique<redis::SimpleString>("OK");

    // Error handling labels
    syntax_error:
    return std::make_unique<redis::Error>("ERR syntax error");

    out_of_range:
    return std::make_unique<redis::Error>("ERR value is not an integer or out of range");
}

/**
 * GET COMMAND IMPLEMENTATION
 * ==========================
 * Redis GET command - retrieves value for a key.
 * 
 * SYNTAX: GET <key>
 * 
 * @param req - Command vector ["get", "key"]
 * @return BulkString(value) if found, NullString if not found
 */
cmd_ret_type redis_get(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "get") {
        throw RedisServerError("Bad input");
    }

    // Must have exactly one argument (the key)
    if (req.size() != 2) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'get' command");
    }
    
    // Try to get the value
    std::string output;
    bool found = RedisStore::getInstance().get(req[1], output);

    if (!found) {
        // Key doesn't exist or expired
        return std::make_unique<redis::NullString>();
    }
    
    // Key found - return value as bulk string
    return std::make_unique<redis::SimpleString>(output);
}

/**
 * EXISTS COMMAND IMPLEMENTATION
 * =============================
 * Redis EXISTS command - checks if keys exist.
 * 
 * SYNTAX: EXISTS <key1> [key2] [key3] ...
 * 
 * @param req - Command vector ["exists", "key1", "key2", ...]
 * @return Integer(count) - number of keys that exist
 */
cmd_ret_type redis_exists(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "exists") {
        throw RedisServerError("Bad input");
    }

    int count = 0;
    int i = 1;  // Start after "exists"

    // Must have at least one key to check
    if (req.size() < 2) {
        return std::make_unique<redis::Error>("ERR syntax error");
    }
    
    // Check each key
    while(i < req.size()) {
        if (RedisStore::getInstance().exists(req[i])) {
            count++;
        }
        i++;
    }
    
    return std::make_unique<redis::Integer>(count);
}

/**
 * DEL COMMAND IMPLEMENTATION
 * ==========================
 * Redis DEL command - deletes keys.
 * 
 * SYNTAX: DEL <key1> [key2] [key3] ...
 * 
 * @param req - Command vector ["del", "key1", "key2", ...]
 * @return Integer(count) - number of keys that were deleted
 */
cmd_ret_type redis_del(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "del") {
        throw RedisServerError("Bad input");
    }

    int count = 0;
    int i = 1;  // Start after "del"

    // Must have at least one key to delete
    if (req.size() < 2) {
        return std::make_unique<redis::Error>("ERR syntax error");
    }

    // Delete each key
    while(i < req.size()) {
        count += RedisStore::getInstance().erase(req[i]);
        i++;
    }
    
    return std::make_unique<redis::Integer>(count);
}

/**
 * INCR COMMAND IMPLEMENTATION
 * ===========================
 * Redis INCR command - increments a numeric value by 1.
 * 
 * SYNTAX: INCR <key>
 * 
 * BEHAVIOR:
 * - If key exists and value is numeric: increment by 1
 * - If key doesn't exist: create with value 1
 * - If value is not numeric: return error
 * 
 * @param req - Command vector ["incr", "key"]
 * @return Integer(new_value) on success, Error on failure
 */
cmd_ret_type redis_incr(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "incr") {
        throw RedisServerError("Bad input");
    }

    // Must have exactly one argument (the key)
    if (req.size() != 2) {
        return std::make_unique<redis::Error>("ERR syntax error");
    }

    try {
        // Increment the value (reverse=false for increment)
        int64_t res = RedisStore::getInstance().incr(req[1], false);
        return std::make_unique<redis::Integer>(res);
    } catch (const std::exception& e) {
        // Value is not numeric
        goto out_of_range;
    }

    out_of_range:
    return std::make_unique<redis::Error>("ERR value is not an integer or out of range");
}

/**
 * DECR COMMAND IMPLEMENTATION
 * ===========================
 * Redis DECR command - decrements a numeric value by 1.
 * 
 * SYNTAX: DECR <key>
 * 
 * BEHAVIOR:
 * - If key exists and value is numeric: decrement by 1
 * - If key doesn't exist: create with value -1
 * - If value is not numeric: return error
 * 
 * @param req - Command vector ["decr", "key"]
 * @return Integer(new_value) on success, Error on failure
 */
cmd_ret_type redis_decr(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "decr") {
        throw RedisServerError("Bad input");
    }

    // Must have exactly one argument (the key)
    if (req.size() != 2) {
        return std::make_unique<redis::Error>("ERR syntax error");
    }

    try {
        // Decrement the value (reverse=true for decrement)
        int64_t res = RedisStore::getInstance().incr(req[1], true);
        return std::make_unique<redis::Integer>(res);
    } catch (const std::exception& e) {
        // Value is not numeric
        goto out_of_range;
    }

    out_of_range:
    return std::make_unique<redis::Error>("ERR value is not an integer or out of range");
}

/**
 * LPUSH COMMAND IMPLEMENTATION
 * ============================
 * Redis LPUSH command - pushes values to the left (head) of a list.
 * 
 * SYNTAX: LPUSH <key> <value1> [value2] [value3] ...
 * 
 * BEHAVIOR:
 * - If key doesn't exist: creates new list
 * - Values are pushed to the left (head) of the list
 * - Multiple values are pushed in order (first value becomes head)
 * 
 * @param req - Command vector ["lpush", "key", "value1", "value2", ...]
 * @return Integer(new_length) - length of list after pushing
 */
cmd_ret_type redis_lpush(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "lpush") {
        throw RedisServerError("Bad input");
    }

    // Must have at least key and one value
    if (req.size() < 3) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'lpush' command");
    }

    // Collect all values to push
    int i = 2;  // Start after "lpush key"
    std::vector<std::string> vals;
    while (i < req.size()) {
        vals.push_back(req[i]);
        i++;
    }
    
    // Push values to left of list (reverse=false)
    int res = RedisStore::getInstance().lpush(req[1], vals, false);
    return std::make_unique<redis::Integer>(res);
}

/**
 * RPUSH COMMAND IMPLEMENTATION
 * ============================
 * Redis RPUSH command - pushes values to the right (tail) of a list.
 * 
 * SYNTAX: RPUSH <key> <value1> [value2] [value3] ...
 * 
 * BEHAVIOR:
 * - If key doesn't exist: creates new list
 * - Values are pushed to the right (tail) of the list
 * - Multiple values are pushed in order (last value becomes tail)
 * 
 * @param req - Command vector ["rpush", "key", "value1", "value2", ...]
 * @return Integer(new_length) - length of list after pushing
 */
cmd_ret_type redis_rpush(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "rpush") {
        throw RedisServerError("Bad input");
    }

    // Must have at least key and one value
    if (req.size() < 3) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'rpush' command");
    }

    // Collect all values to push
    int i = 2;  // Start after "rpush key"
    std::vector<std::string> vals;
    while (i < req.size()) {
        vals.push_back(req[i]);
        i++;
    }
    
    // Push values to right of list (reverse=true)
    int res = RedisStore::getInstance().lpush(req[1], vals, true);
    return std::make_unique<redis::Integer>(res);
}

/**
 * LRANGE COMMAND IMPLEMENTATION
 * =============================
 * Redis LRANGE command - gets a range of elements from a list.
 * 
 * SYNTAX: LRANGE <key> <start> <end>
 * 
 * INDEXING:
 * - 0-based indexing
 * - Negative indices count from end (-1 = last element)
 * - Out of range indices are clamped to list bounds
 * 
 * @param req - Command vector ["lrange", "key", "start", "end"]
 * @return Array of BulkStrings containing the range
 */
cmd_ret_type redis_lrange(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "lrange") {
        throw RedisServerError("Bad input");
    }

    // Must have exactly key, start, and end
    if (req.size() != 4) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'lrange' command");
    }

    int64_t start, end;
    std::vector<std::string> res;
    std::unique_ptr<redis::Array> arr = std::make_unique<redis::Array>();
    
    // Parse start and end indices
    try {
        start = std::stoll(req[2]);
        end = std::stoll(req[3]);
    } catch (const std::exception& e) {
        goto out_of_range;
    }

    // Get the range from the list
    res = RedisStore::getInstance().lrange(req[1], start, end);

    // Convert to RESP Array format
    for (auto str : res) {
        arr->add_element(std::make_unique<redis::BulkString>(str));
    }

    return std::move(arr);

    out_of_range:
    return std::make_unique<redis::Error>("ERR value is not an integer or out of range");
}

/**
 * SAVE COMMAND IMPLEMENTATION
 * ===========================
 * Redis SAVE command - saves current state to disk.
 * 
 * SYNTAX: SAVE
 * 
 * @param req - Command vector ["save"]
 * @return SimpleString("OK") on success, Error on failure
 */
cmd_ret_type redis_save(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "save") {
        throw RedisServerError("Bad input");
    }

    // Must have no arguments
    if (req.size() > 1) {
        return std::make_unique<redis::Error>
        ("ERR wrong number of arguments for 'save' command");
    }

    // Attempt to save state to disk
    if (RedisStore::getInstance().dump()) {
        return std::make_unique<redis::SimpleString>("OK");
    }
    
    return std::make_unique<redis::Error>("Could not save!, make sure statefile path exists!");
}

/**
 * CONFIG GET COMMAND IMPLEMENTATION
 * =================================
 * Redis CONFIG GET command - returns configuration values.
 * 
 * NOTE: This is a simplified implementation for redis-benchmark compatibility.
 * In a real Redis server, this would return actual configuration values.
 * 
 * @param req - Command vector ["config", "get", "setting"]
 * @return Array with hardcoded values
 */
cmd_ret_type redis_config_get(const std::vector<std::string>& req) {

    // Hardcoded response for redis-benchmark compatibility
    // This returns some dummy configuration values
    std::unique_ptr<redis::Array> arr = std::make_unique<redis::Array>();
    arr->add_element(std::make_unique<redis::BulkString>("900"));  // Some config value
    arr->add_element(std::make_unique<redis::BulkString>("1"));    // Another config value
    return arr;  // RVO (Return Value Optimization) makes move unnecessary
}

/**
 * CONFIG COMMAND IMPLEMENTATION
 * =============================
 * Redis CONFIG command - configuration management.
 * 
 * SYNTAX: CONFIG GET <setting>
 * 
 * NOTE: This is a minimal implementation that only supports CONFIG GET.
 * 
 * @param req - Command vector ["config", "get", "setting"]
 * @return Result from redis_config_get()
 */
cmd_ret_type redis_config(const std::vector<std::string>& req) {

    // Validate command name
    if (req.size() == 0 || req[0] != "config") {
        throw RedisServerError("Bad input");
    }
    
    // Delegate to CONFIG GET implementation
    return redis_config_get(req);
}
