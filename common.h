/**
 * COMMON UTILITIES AND ERROR HANDLING
 * ===================================
 * This file contains shared utilities, error classes, and helper functions
 * used throughout the Redis server implementation.
 * 
 * CONTENTS:
 * - System includes for networking, I/O, and utilities
 * - Error handling classes for different types of failures
 * - Utility functions for string manipulation and socket operations
 * - Helper functions for exact byte reading/writing
 */

#pragma once

// Standard C library includes
#include <stdio.h>      // For printf, perror (error reporting)
#include <stdlib.h>     // For exit, EXIT_FAILURE
#include <iostream>     // For std::cout, std::cerr
#include <cstring>      // For strlen, strerror
#include <sstream>      // For string stream operations
#include <cassert>      // For assert macro (debugging)
#include <vector>       // For std::vector
#include <chrono>       // For time operations

// POSIX networking includes
#include <sys/socket.h>  // For socket, bind, listen, accept
#include <unistd.h>      // For close, read, write
#include <arpa/inet.h>   // For sockaddr_in, htons, INADDR_ANY

// Third-party includes
#include <boost/asio.hpp> // For networking utilities (if used)

/**
 * SYSTEM ERROR HANDLING
 * =====================
 * Prints error message with system error details and exits program.
 * Used for fatal system call failures (socket, bind, etc.).
 * 
 * @param msg - Error message to display
 */
void die(const char* msg);

/**
 * SOCKET OPERATIONS
 * ================
 * Functions for reliable socket I/O operations.
 */

/**
 * Read exactly n_bytes from socket.
 * Keeps reading until exactly n_bytes are received or error occurs.
 * 
 * @param fd - Socket file descriptor
 * @param buf - Buffer to store received data
 * @param n_bytes - Exact number of bytes to read
 * @return Number of bytes read (should equal n_bytes on success)
 */
int recv_exactly(int fd, char* buf, size_t n_bytes);

/**
 * Write exactly n_bytes to socket.
 * Keeps writing until exactly n_bytes are sent or error occurs.
 * 
 * @param fd - Socket file descriptor  
 * @param buf - Data to send
 * @param n_bytes - Exact number of bytes to write
 * @return Number of bytes written (should equal n_bytes on success)
 */
int write_exactly(int fd, const char* buf, size_t n_bytes);

/**
 * STRING UTILITIES
 * ===============
 */

/**
 * Convert string to lowercase.
 * Creates a new lowercase copy of the input string.
 * 
 * @param str - Input string to convert
 * @return Lowercase copy of input string
 */
std::string to_lower(const std::string& str);

/**
 * ERROR HANDLING CLASSES
 * ======================
 * Custom exception classes for different types of errors.
 * All inherit from std::runtime_error for consistent error handling.
 */

/**
 * PROTOCOL ERROR
 * ==============
 * Thrown when RESP protocol parsing fails or invalid protocol data received.
 * Examples:
 * - Malformed RESP array format
 * - Invalid bulk string length
 * - Missing CRLF terminators
 */
class IncorrectProtocol : public std::runtime_error {
public:
    /**
     * Constructor with error message.
     * @param message - Description of the protocol error
     */
    explicit IncorrectProtocol(const std::string& message) : std::runtime_error(message) {}
};

/**
 * SYSTEM CALL FAILURE
 * ===================
 * Thrown when system calls (socket operations, file I/O) fail.
 * Examples:
 * - Socket creation failure
 * - Bind/listen failures
 * - File read/write errors
 */
class SysCallFailure : public std::runtime_error {
public:
    /**
     * Constructor with error message.
     * @param message - Description of the system call failure
     */
    explicit SysCallFailure(const std::string& message) : std::runtime_error(message) {}
};

/**
 * REDIS SERVER ERROR
 * ==================
 * Thrown for Redis server-specific errors.
 * Examples:
 * - Command not found
 * - Invalid command arguments
 * - Server configuration errors
 */
class RedisServerError : public std::runtime_error {
public:
    /**
     * Constructor with error message.
     * @param message - Description of the Redis server error
     */
    explicit RedisServerError(const std::string& message) : std::runtime_error(message) {}
};
