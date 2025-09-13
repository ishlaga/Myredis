/**
 * REDIS SERVER CONFIGURATION
 * ==========================
 * This file defines the configuration system for the Redis server.
 * 
 * CONFIGURATION SOURCE:
 * - Configuration is loaded from config.json file
 * - JSON format allows easy modification of server settings
 * - Global configuration object accessible throughout the server
 * 
 * CONFIGURATION OPTIONS:
 * - port: TCP port number for server to listen on
 * - statefile: Path to file for data persistence
 * - snapshot_period: Minutes between automatic data saves
 */

#pragma once

#include "common.h"  // For shared utilities and error handling

/**
 * CONFIGURATION FILE NAME
 * =======================
 * Name of the JSON configuration file to read from.
 * Should be in the same directory as the server executable.
 */
#define CONFIG_FILE "config.json"

namespace redis {
    
    /**
     * SERVER CONFIGURATION STRUCTURE
     * ==============================
     * Contains all configurable parameters for the Redis server.
     * 
     * MEMBERS:
     * - port: TCP port number (e.g., 6379 for standard Redis)
     * - statefile: File path for data persistence (e.g., "state.json")
     * - snapshot_period: Minutes between automatic saves (e.g., 15)
     */
    struct config {
        int port;                    // Server listening port
        std::string statefile;       // Data persistence file path
        int snapshot_period;         // Auto-save interval in minutes
    };
    
    /**
     * GLOBAL CONFIGURATION INSTANCE
     * =============================
     * Single global configuration object accessible throughout the server.
     * Populated by read_config() during server startup.
     */
    extern config GlobalConfig;
    
    /**
     * CONFIGURATION LOADER
     * ====================
     * Reads configuration from config.json file and populates GlobalConfig.
     * 
     * @return true if configuration loaded successfully, false on error
     * 
     * ERROR HANDLING:
     * - Returns false if config.json doesn't exist
     * - Returns false if JSON parsing fails
     * - Returns false if required fields are missing
     */
    bool read_config();
}
