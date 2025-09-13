/**
 * REDIS RESP PROTOCOL PARSER
 * ==========================
 * This class handles parsing of the Redis RESP (Redis Serialization Protocol).
 * 
 * RESP is the protocol Redis clients use to communicate with the server.
 * It's a text-based protocol that uses special characters to denote data types:
 * 
 * RESP DATA TYPES:
 * - Simple Strings: +OK\r\n
 * - Errors: -Error message\r\n  
 * - Integers: :1000\r\n
 * - Bulk Strings: $6\r\nfoobar\r\n
 * - Arrays: *2\r\n$3\r\nfoo\r\n$3\r\nbar\r\n
 * 
 * EXAMPLE REDIS COMMAND IN RESP:
 * SET mykey myvalue
 * Becomes: *3\r\n$3\r\nSET\r\n$5\r\nmykey\r\n$7\r\nmyvalue\r\n
 * 
 * This parser reads bytes from a socket and converts them into 
 * vector<string> commands that the Redis server can process.
 */

#pragma once
#include "common.h"

// Special string returned for Redis NULL bulk strings ($-1\r\n)
#define NULL_BULK_STRING "NULL"

// Maximum bytes to read from socket in one call (8KB buffer)
#define READ_CACHE_MAX 8192

// Maximum size for any single RESP item (512MB limit)
#define ITEM_LEN_MAX 536870912 // 512 MB

class RESPParser {

private:
    // File descriptor for the client socket we're reading from
    int _read_fd = -1; 
    
    // Internal buffer to cache data read from socket
    // We may read more data than needed for one command, so we cache it
    std::string _read_cache = "";

protected:
    /**
     * VALIDATION METHODS
     * ==================
     * These methods validate different parts of RESP protocol
     */
    
    /**
     * Validates array size line: "*<number-of-elements>\r\n"
     * Example: "*3\r\n" for array with 3 elements
     * @param size_item - The line to validate
     * @return true if valid array size format
     */
    bool _validate_array_size(const std::string& size_item);
    
    /**
     * Validates bulk string size line: "$<length>\r\n"  
     * Example: "$5\r\n" for bulk string of 5 characters
     * @param size_item - The line to validate
     * @return true if valid bulk string size format
     */
    bool _validate_bstr_size(const std::string& size_item);
    
    /**
     * Validates that a string ends with CRLF (\r\n)
     * All RESP items must be terminated with \r\n
     * @param bstr - String to check
     * @return true if ends with \r\n
     */
    bool _validate_crlf(const std::string& bstr);
    
    /**
     * Checks if our cache contains a complete RESP item (ends with \r\n)
     * If yes, extracts it and updates the cache
     * @param item - Output parameter, populated with the complete item
     * @return true if complete item found and extracted
     */
    bool _cache_has_valid_item(std::string& item);
    
    /**
     * Reads more data from socket into the cache
     * Called when we need more data to complete a RESP item
     */
    void _update_cache();

    /**
     * LOW-LEVEL SOCKET READING
     * ========================
     * Read up to n_bytes from the client socket
     * @param n_bytes - Maximum number of bytes to read
     * @return String containing the data read from socket
     */
    std::string read_from_fd(int n_bytes);

    /**
     * Read the next complete RESP item from the socket
     * An item is a line terminated by \r\n
     * This may require multiple socket reads if the item is incomplete
     * @return Complete RESP item including \r\n terminator
     */
    std::string read_next_item();

public:
    /**
     * CONSTRUCTOR
     * ===========
     * Initialize parser with a client socket file descriptor
     * @param fd - File descriptor of client socket to read from
     */
    RESPParser(int fd) {
        _read_fd = fd;
        _read_cache = "";
    }

    /**
     * MAIN PARSING METHOD
     * ===================
     * Read a complete Redis command from the client socket.
     * 
     * Redis commands are sent as RESP arrays of bulk strings:
     * Example: SET key value
     * RESP: *3\r\n$3\r\nSET\r\n$3\r\nkey\r\n$5\r\nvalue\r\n
     * 
     * This method parses this format and returns a vector:
     * ["SET", "key", "value"]
     * 
     * @return Vector of strings where first element is command name,
     *         remaining elements are arguments
     */
    std::vector<std::string> read_new_request();
};
