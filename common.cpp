/**
 * COMMON UTILITIES IMPLEMENTATION
 * ===============================
 * This file implements the utility functions and error handling
 * declared in common.h.
 * 
 * KEY FEATURES:
 * - Fatal error handling with system error reporting
 * - Reliable socket I/O operations (exact byte reading/writing)
 * - String manipulation utilities
 */

#include "common.h"

/**
 * FATAL ERROR HANDLER
 * ===================
 * Prints system error message and exits program.
 * Used for unrecoverable system call failures.
 * 
 * @param msg - Error message to display
 */
void die(const char* msg) {
    // perror() prints the message followed by ": " and the system error
    // Example: "socket: Address already in use"
    perror(msg);
    
    // Exit with failure status code
    exit(EXIT_FAILURE);
}

/**
 * STRING TO LOWERCASE CONVERTER
 * =============================
 * Converts all characters in a string to lowercase.
 * Creates a new string rather than modifying the original.
 * 
 * @param str - Input string to convert
 * @return New string with all characters in lowercase
 */
std::string to_lower(const std::string& str) {
    std::string result = str;  // Copy input string
    
    // Use std::transform with lambda to convert each character
    std::transform(result.begin(), result.end(), result.begin(), 
        [](unsigned char c) { 
            return std::tolower(c); 
        });
    
    return result;
}

/**
 * RELIABLE SOCKET RECEIVE
 * =======================
 * Reads exactly n_bytes from socket, handling partial reads.
 * 
 * WHY THIS IS NEEDED:
 * - TCP is a stream protocol - data may arrive in chunks
 * - recv() may return fewer bytes than requested
 * - We need to keep reading until we get exactly what we need
 * 
 * @param fd - Socket file descriptor
 * @param buf - Buffer to store received data
 * @param n_bytes - Exact number of bytes to read
 * @return 0 on success, -1 on error
 */
int recv_exactly(int fd, char* buf, size_t n_bytes) {
    while (n_bytes > 0) {
        // Try to read remaining bytes
        ssize_t bytesRead = recv(fd, buf, n_bytes, 0);
        
        if (bytesRead <= 0) {
            // Error or connection closed
            perror("recv");
            return -1;
        }
        
        // Sanity check - should never read more than requested
        assert((size_t)bytesRead <= n_bytes);
        
        // Update counters for next iteration
        n_bytes -= (size_t)bytesRead;  // Reduce remaining bytes
        buf += (size_t)bytesRead;      // Advance buffer pointer
    }
    
    return 0;  // Success - read exactly n_bytes
}

/**
 * RELIABLE SOCKET SEND
 * ====================
 * Writes exactly n_bytes to socket, handling partial writes.
 * 
 * WHY THIS IS NEEDED:
 * - TCP may not send all data in one call
 * - send() may send fewer bytes than requested
 * - We need to keep sending until all data is transmitted
 * 
 * @param fd - Socket file descriptor
 * @param buf - Data to send
 * @param n_bytes - Exact number of bytes to write
 * @return 0 on success, -1 on error
 */
int write_exactly(int fd, const char* buf, size_t n_bytes) {
    while (n_bytes > 0) {
        // Try to send remaining bytes
        ssize_t bytesSent = send(fd, buf, n_bytes, 0);
        
        if (bytesSent <= 0) {
            // Error or connection closed
            perror("send");
            return -1;
        }
        
        // Sanity check - should never send more than requested
        assert((size_t)bytesSent <= n_bytes);
        
        // Update counters for next iteration
        n_bytes -= (size_t)bytesSent;  // Reduce remaining bytes
        buf += (size_t)bytesSent;      // Advance buffer pointer
    }
    
    return 0;  // Success - sent exactly n_bytes
}
