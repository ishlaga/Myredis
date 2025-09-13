/**
 * REDIS RESPONSE OBJECT IMPLEMENTATION
 * ====================================
 * This file contains the implementation details for Redis response objects.
 * 
 * CONTENTS:
 * - Static member initialization for CRLF constant
 * - Any other implementation details for RObject hierarchy
 */

#include "type.h"

/**
 * CRLF STATIC MEMBER INITIALIZATION
 * =================================
 * Initialize the static CRLF constant used by all RESP response types.
 * 
 * CRLF (\r\n) is required by the RESP protocol to terminate all responses.
 * This constant is shared across all RObject instances to ensure
 * consistent formatting.
 */
std::string redis::RObject::CRLF = "\r\n";
