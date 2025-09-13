/**
 * REDIS RESPONSE OBJECT TYPES
 * ===========================
 * This file defines the Redis response object hierarchy for the RESP protocol.
 * 
 * RESP (Redis Serialization Protocol) defines 5 response types:
 * 1. Simple String: +OK\r\n
 * 2. Error: -Error message\r\n  
 * 3. Integer: :1000\r\n
 * 4. Bulk String: $5\r\nhello\r\n
 * 5. Array: *2\r\n$3\r\nfoo\r\n$3\r\nbar\r\n
 * 
 * DESIGN PATTERN:
 * - Base class RObject with virtual methods for serialization
 * - Each response type inherits from RObject
 * - Polymorphic serialization to RESP format
 * - CRLF (\r\n) termination for all types
 * 
 * USAGE:
 * Commands return unique_ptr<RObject>, which gets serialized to RESP
 * and sent back to the client.
 */

#include "common.h"

namespace redis {

    /**
     * BASE RESPONSE OBJECT CLASS
     * ==========================
     * Abstract base class for all Redis response types.
     * Defines the interface for RESP protocol serialization.
     */
    class RObject {
    
    public:
        /**
         * Virtual destructor for proper cleanup of derived classes.
         */
        virtual ~RObject() {};
        
        /**
         * Get the RESP prefix character for this response type.
         * @return Single character prefix ("+", "-", ":", "$", "*")
         */
        virtual std::string prefix() = 0;
        
        /**
         * Serialize this object to RESP protocol format.
         * @return Complete RESP string ready to send to client
         */
        virtual std::string serialize() = 0;
        
        /**
         * Static CRLF constant used by all response types.
         * RESP protocol requires \r\n termination for all responses.
         */
        static std::string CRLF;
    };

    /**
     * SIMPLE STRING RESPONSE
     * =====================
     * RESP Format: +<string>\r\n
     * 
     * Used for:
     * - Success responses: "+OK\r\n"
     * - Status messages: "+PONG\r\n"
     * - Simple text responses
     * 
     * Characteristics:
     * - Cannot contain \r or \n characters
     * - Used for short, simple messages
     */
    class SimpleString : public RObject {
    
    public:
        /**
         * Constructor with string content.
         * @param input - The string to wrap in SimpleString response
         */
        SimpleString(const std::string& input) {
            str = input;
        }
        
        /**
         * Simple strings use "+" prefix.
         * @return "+"
         */
        std::string prefix() override {
            return "+";
        }
        
        /**
         * Serialize to RESP format: +<string>\r\n
         * @return Complete RESP simple string
         */
        std::string serialize() override {
            return prefix() + str + CRLF;
        }
        
    private:
        std::string str;  // The actual string content
    };

    /**
     * ERROR RESPONSE
     * =============
     * RESP Format: -<error message>\r\n
     * 
     * Used for:
     * - Command errors: "-ERR unknown command\r\n"
     * - Syntax errors: "-ERR syntax error\r\n"
     * - Type errors: "-ERR value is not an integer\r\n"
     * 
     * Characteristics:
     * - Indicates an error condition
     * - Client should treat as error, not normal response
     */
    class Error : public RObject {
    
    public:
        /**
         * Constructor with error message.
         * @param input - The error message to send to client
         */
        Error(const std::string& input) {
            str = input;
        }
        
        /**
         * Errors use "-" prefix.
         * @return "-"
         */
        std::string prefix() override {
            return "-";
        }
        
        /**
         * Serialize to RESP format: -<error message>\r\n
         * @return Complete RESP error response
         */
        std::string serialize() override {
            return prefix() + str + CRLF;
        }
        
    private:
        std::string str;  // The error message
    };

    /**
     * INTEGER RESPONSE
     * ===============
     * RESP Format: :<integer>\r\n
     * 
     * Used for:
     * - Counts: ":5\r\n" (number of keys deleted)
     * - Numeric results: ":1000\r\n" (incremented value)
     * - Status codes: ":1\r\n" (key exists)
     * 
     * Characteristics:
     * - Represents signed 64-bit integers
     * - No decimal places (integers only)
     */
    class Integer : public RObject {
    
    public:
        /**
         * Constructor with integer value.
         * @param input - The integer value to send
         */
        Integer(int input) {
            val = input;
        }
        
        /**
         * Integers use ":" prefix.
         * @return ":"
         */
        std::string prefix() override {
            return ":";
        }
        
        /**
         * Serialize to RESP format: :<integer>\r\n
         * @return Complete RESP integer response
         */
        std::string serialize() override {
            return prefix() + std::to_string(val) + CRLF;
        }
        
    private:
        int val;  // The integer value
    };

    /**
     * BULK STRING RESPONSE
     * ====================
     * RESP Format: $<length>\r\n<string>\r\n
     * 
     * Used for:
     * - Binary data: "$5\r\nhello\r\n"
     * - Large strings: "$1000\r\n<1000 chars>\r\n"
     * - Any string that might contain \r or \n
     * 
     * Characteristics:
     * - Can contain any binary data
     * - Length is explicitly specified
     * - Can be empty: "$0\r\n\r\n"
     */
    class BulkString : public RObject {
    
    public:
        /**
         * Constructor with string content.
         * @param input - The string to wrap in BulkString response
         */
        BulkString(const std::string& input) {
            str = input;
        }
        
        /**
         * Bulk strings use "$" prefix.
         * @return "$"
         */
        std::string prefix() override {
            return "$";
        }
        
        /**
         * Serialize to RESP format: $<length>\r\n<string>\r\n
         * @return Complete RESP bulk string response
         */
        std::string serialize() override {
            return prefix() + std::to_string(str.size()) + CRLF
                            + str + CRLF;
        }
        
    private:
        std::string str;  // The string content
    };

    /**
     * NULL STRING RESPONSE
     * ====================
     * RESP Format: $-1\r\n
     * 
     * Used for:
     * - Missing values: GET on non-existent key
     * - Null results: when operation returns nothing
     * 
     * Characteristics:
     * - Special case of bulk string with length -1
     * - Indicates "no value" or "not found"
     * - Client should interpret as null/nil
     */
    class NullString : public RObject {
    
    public:
        /**
         * Constructor creates null string response.
         * Always represents the same RESP format: $-1\r\n
         */
        NullString() {
            str = "-1";  // Length of -1 indicates null
        }
        
        /**
         * Null strings use "$" prefix (like bulk strings).
         * @return "$"
         */
        std::string prefix() override {
            return "$";
        }
        
        /**
         * Serialize to RESP format: $-1\r\n
         * @return Complete RESP null string response
         */
        std::string serialize() override {
            return prefix() + str + CRLF;
        }
        
    private:
        std::string str;  // Always "-1" for null strings
    };

    /**
     * ARRAY RESPONSE
     * =============
     * RESP Format: *<count>\r\n<element1><element2>...<elementN>
     * 
     * Used for:
     * - Multiple values: "*2\r\n$3\r\nfoo\r\n$3\r\nbar\r\n"
     * - List results: LRANGE command returns array
     * - Complex responses: nested data structures
     * 
     * Characteristics:
     * - Can contain any RESP type as elements
     * - Elements are serialized recursively
     * - Can be empty: "*0\r\n"
     * - Supports nested arrays
     */
    class Array : public RObject {
    
    public:
        /**
         * Constructor creates empty array.
         */
        Array() {}
        
        /**
         * Arrays use "*" prefix.
         * @return "*"
         */
        std::string prefix() override {
            return "*";
        }
        
        /**
         * Serialize to RESP format: *<count>\r\n<elements>
         * @return Complete RESP array response
         */
        std::string serialize() override {
            // Start with array header: *<count>\r\n
            std::string res = prefix() + std::to_string(array.size()) + CRLF;
            
            // Serialize each element
            for (const auto& it : array) {
                res += it->serialize();
            }
            
            return res;
        }
        
        /**
         * Add an element to the array.
         * Takes ownership of the RObject via unique_ptr.
         * 
         * @param robj - Unique pointer to RObject to add
         */
        void add_element(std::unique_ptr<RObject> robj) {
            array.emplace_back(std::move(robj));
        }
        
        // Prevent copying (arrays own their elements)
        Array(const Array&) = delete;
        Array& operator=(const Array&) = delete;
        
    private:
        /**
         * Vector of unique pointers to RObject elements.
         * Each element can be any RESP type (SimpleString, BulkString, etc.)
         */
        std::vector<std::unique_ptr<RObject>> array;
    };
    
}  // namespace redis
