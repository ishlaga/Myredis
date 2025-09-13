/**
 * REDIS COMMAND INTERFACE
 * =======================
 * This file defines the interface for Redis command implementations.
 * 
 * ARCHITECTURE:
 * - Each Redis command is implemented as a separate function
 * - Commands take a vector of strings (parsed from RESP protocol)
 * - Commands return a unique_ptr to RObject (Redis response object)
 * - get_redis_func() maps command names to their implementations
 * 
 * COMMAND PROCESSING FLOW:
 * 1. Client sends RESP command: "*3\r\n$3\r\nSET\r\n$3\r\nkey\r\n$5\r\nvalue\r\n"
 * 2. RESPParser converts to: ["SET", "key", "value"]
 * 3. server.cpp calls get_redis_func("SET") to get handler
 * 4. Handler executes: redis_set(["SET", "key", "value"])
 * 5. Handler returns RObject (e.g., SimpleString("OK"))
 * 6. RObject.serialize() converts to RESP: "+OK\r\n"
 * 7. Response sent back to client
 * 
 * SUPPORTED COMMANDS:
 * - Basic: PING, ECHO
 * - Key-Value: SET, GET, EXISTS, DEL
 * - Numeric: INCR, DECR
 * - Lists: LPUSH, RPUSH, LRANGE
 * - System: SAVE, CONFIG
 */

#pragma once
#include<unordered_map>  // For command name -> function mapping
#include "common.h"       // Shared utilities and error handling
#include "type.h"         // Redis response object types (RObject)

/**
 * COMMAND RETURN TYPE
 * ==================
 * All Redis commands return a unique_ptr to RObject.
 * RObject represents different Redis response types:
 * - SimpleString: "+OK\r\n"
 * - Error: "-Error message\r\n"
 * - Integer: ":1000\r\n"
 * - BulkString: "$5\r\nhello\r\n"
 * - Array: "*2\r\n$3\r\nfoo\r\n$3\r\nbar\r\n"
 */
using cmd_ret_type = std::unique_ptr<redis::RObject>; 

/**
 * COMMAND FUNCTION MACRO
 * ======================
 * This macro declares a Redis command function.
 * 
 * Usage: REDIS_CMD(set) expands to:
 * cmd_ret_type redis_set(const std::vector<std::string>& req);
 * 
 * Each command function:
 * - Takes a vector of strings (command + arguments)
 * - Returns a unique_ptr to RObject (the response)
 * - Is implemented in cmds.cpp
 */
#define REDIS_CMD(NAME) cmd_ret_type redis_##NAME(const std::vector<std::string>& req);

/**
 * COMMAND FUNCTION TYPE
 * ====================
 * Function pointer type for Redis commands.
 * Used by get_redis_func() to map command names to implementations.
 */
using redis_func_type = std::function<cmd_ret_type(const std::vector<std::string>&)>;

/**
 * COMMAND DECLARATIONS
 * ====================
 * These macros declare all supported Redis commands.
 * Each command is implemented in cmds.cpp.
 */

// Basic connectivity commands
REDIS_CMD(ping)    // PING - test server connectivity
REDIS_CMD(echo)    // ECHO <message> - echo back a message

// Key-value operations
REDIS_CMD(set)     // SET <key> <value> [EX seconds] - store key-value pair
REDIS_CMD(get)     // GET <key> - retrieve value for key
REDIS_CMD(exists)  // EXISTS <key> - check if key exists
REDIS_CMD(del)     // DEL <key> - delete a key

// Numeric operations
REDIS_CMD(incr)    // INCR <key> - increment numeric value by 1
REDIS_CMD(decr)    // DECR <key> - decrement numeric value by 1

// List operations
REDIS_CMD(lpush)   // LPUSH <key> <value> - push value to left of list
REDIS_CMD(rpush)   // RPUSH <key> <value> - push value to right of list
REDIS_CMD(lrange)  // LRANGE <key> <start> <end> - get range from list

// System commands
REDIS_CMD(save)    // SAVE - save current state to disk
REDIS_CMD(config)  // CONFIG GET/SET - get/set configuration

/**
 * COMMAND DISPATCHER
 * =================
 * Maps command names to their implementation functions.
 * 
 * @param cmd_name - The command name (e.g., "SET", "GET")
 * @return Function pointer to the command implementation
 * 
 * USAGE:
 * auto func = get_redis_func("SET");
 * auto result = func({"SET", "mykey", "myvalue"});
 */
redis_func_type get_redis_func(const std::string& cmd_name);
