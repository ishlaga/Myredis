/**
 * REDIS CONFIGURATION IMPLEMENTATION
 * ==================================
 * This file implements the configuration loading system for the Redis server.
 * 
 * CONFIGURATION PROCESS:
 * 1. Search current directory for config.json
 * 2. Parse JSON file and extract configuration values
 * 3. Populate GlobalConfig structure
 * 4. Validate required fields are present
 * 
 * ERROR HANDLING:
 * - Returns false if config.json not found
 * - Returns false if JSON parsing fails
 * - Returns false if required fields missing
 * - Prints error messages for debugging
 */

#include <filesystem>      // For cross-platform path handling
#include <fstream>         // For file I/O operations
#include <nlohmann/json.hpp> // For JSON parsing
#include "config.h"

// Namespace alias for cleaner code
namespace fs = std::filesystem;

/**
 * GLOBAL CONFIGURATION INSTANCE
 * =============================
 * Single global configuration object accessible throughout the server.
 * This is the instance that gets populated by read_config().
 */
redis::config redis::GlobalConfig;

/**
 * CONFIGURATION LOADER IMPLEMENTATION
 * ===================================
 * Reads configuration from config.json file in the current directory.
 * 
 * SEARCH PROCESS:
 * 1. Get current working directory
 * 2. Iterate through directory entries
 * 3. Look for file matching CONFIG_FILE ("config.json")
 * 4. Parse JSON and extract configuration values
 * 
 * @return true if configuration loaded successfully, false on error
 */
bool redis::read_config() {

    // Get the current working directory
    fs::path current_path = fs::current_path();

    // Search through all files in current directory
    for (const auto& entry : fs::directory_iterator(current_path)) {

        // Check if this file is our config file
        if (entry.path().filename() == CONFIG_FILE) {
            
            // Try to open the config file
            std::ifstream config(entry.path());
            if (config.is_open()) {
                
                try {
                    // Parse the JSON file
                    nlohmann::json json = nlohmann::json::parse(config);

                    // VALIDATE AND LOAD SNAPSHOT PERIOD
                    // ==================================
                    // Check if snapshot_period field exists
                    if (json.find("snapshot_period") == json.end()) {
                        std::cout << "Unable to read snapshot config! " << std::endl;
                        return false;
                    } else {
                        // Extract snapshot period (minutes between auto-saves)
                        redis::GlobalConfig.snapshot_period = json["snapshot_period"];
                    }

                    // VALIDATE AND LOAD PORT NUMBER
                    // =============================
                    // Check if port field exists
                    if (json.find("port") == json.end()) {
                        std::cout << "Unable to read port config! " << std::endl;
                        return false;
                    } else {
                        // Extract port number (TCP port for server to listen on)
                        redis::GlobalConfig.port = json["port"];
                    }

                    // Configuration successfully loaded
                    return true;
                    
                } catch (const std::exception& e) {
                    // JSON parsing failed
                    std::cout << "Error parsing config.json: " << e.what() << std::endl;
                    return false;
                }
                
            } else {
                // Could not open config file
                std::cout << "Error opening config.json" << std::endl;
                break;
            }
        }
    }
    
    // Config file not found in current directory
    std::cout << "config.json not found in current directory" << std::endl;
    return false;
}
