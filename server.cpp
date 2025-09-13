/**
 * REDIS SERVER IMPLEMENTATION
 * ===========================
 * This file contains the main Redis server implementation.
 * 
 * ARCHITECTURE OVERVIEW:
 * - Main server creates and manages client connections
 * - Each client gets its own thread for concurrent processing  
 * - RESPParser handles Redis protocol parsing for each client
 * - Commands are dispatched to appropriate handlers in cmds.cpp
 * - Data is stored in the singleton RedisStore 
 * - Periodic snapshots save state to disk
 * 
 * FLOW:
 * 1. main() initializes config, restores previous state, starts snapshot thread
 * 2. setup_server() creates TCP socket and binds to port
 * 3. handle_clients() accepts new connections and spawns threads
 * 4. handle_client() processes Redis commands from each client
 * 5. process_request() executes commands and sends responses
 */

#include <thread>           // For std::thread - multi-threading support
#include "common.h"         // Shared utilities, error handling, die() function
#include "RESPParser.h"     // Redis RESP protocol parser (converts bytes to commands)
#include "cmds.h"           // Redis command implementations (SET, GET, etc.)
#include "redisstore.h"     // Data storage engine (singleton key-value store)
#include "config.h"         // Configuration management

class RObject;  // Forward declaration - Redis response objects

/**
 * PERIODIC SNAPSHOT THREAD
 * ========================
 * This function runs in a separate background thread to periodically
 * save the current Redis data to disk for persistence.
 * 
 * The snapshot frequency is controlled by GlobalConfig.snapshot_period
 * (configured in config.json)
 */
void periodic_snapshot() {
    while (true) {
        // Call the SAVE command to dump current state to disk
        redis_save({"save"});  // This calls the same function as "SAVE" command
        
        // Sleep for the configured period before next snapshot
        std::this_thread::sleep_for(
            std::chrono::minutes(redis::GlobalConfig.snapshot_period));
    }
}

/**
 * PROCESS INDIVIDUAL CLIENT REQUEST
 * =================================
 * Takes a parsed Redis command (vector of strings) and executes it.
 * Sends the response back to the client through the socket.
 * 
 * @param req - Vector of command parts (e.g., ["SET", "key", "value"])
 * @param client_fd - File descriptor of client socket for sending response
 */
void process_request(const std::vector<std::string>& req, int client_fd) {
    
    // Handle empty requests gracefully
    if (req.size() == 0) {
        return;
    }

    // Special case: redis-cli sends "COMMAND" during handshake
    // We respond with a minimal RESP array containing PING
    if (req[0] == "COMMAND") {
        // RESP format: *1\r\n$4\r\nPING\r\n
        // *1 = array with 1 element
        // $4 = bulk string of length 4
        // PING = the actual string
        // \r\n = CRLF terminators
        const char* response = "*1\r\n$4\r\nPING\r\n";
        write_exactly(client_fd, response, strlen(response));
    } else {
        // Normal Redis command processing:
        
        // 1. Look up the command handler function (e.g., redis_get, redis_set)
        redis_func_type redis_func = get_redis_func(req[0]);
        
        // 2. Execute the command and get response object
        std::unique_ptr<redis::RObject> output = redis_func(req);
        
        // 3. Validate response
        if (output == nullptr) {
            throw RedisServerError("Redis cmd failed to return a valid RObject!");
        }
        
        // 4. Serialize response to RESP format and send to client
        std::string response = output->serialize();
        write_exactly(client_fd, response.c_str(), response.size());
    }
}

/**
 * HANDLE INDIVIDUAL CLIENT CONNECTION
 * ===================================
 * This function runs in its own thread for each connected client.
 * It continuously reads Redis commands from the client and processes them.
 * 
 * @param client_fd - File descriptor for the client socket connection
 */
void handle_client(int client_fd) {
    
    // Create RESP parser for this client's socket
    RESPParser parser(client_fd);
    
    // Main client processing loop
    while(true) {
        try {
            // 1. Read and parse next Redis command from client
            std::vector<std::string> req = parser.read_new_request();
            
            // 2. Validate we got a command
            if (req.size() == 0) {
                throw RedisServerError("Read empty request!");
            }
            
            // 3. Convert command to lowercase for case-insensitive matching
            req[0] = to_lower(req[0]);
            
            // 4. Process the command and send response
            process_request(req, client_fd);
            
        } catch (std::runtime_error& e) {
            // Client disconnected or protocol error - exit this thread
            break;
        }
    }
    
    // Clean up: close client socket
    if (close(client_fd)) {
        die("close");  // die() prints error and exits on system call failure
    }
}

/**
 * SET UP MAIN SERVER SOCKET
 * =========================
 * Creates a TCP socket, binds it to the configured port, and starts listening.
 * Returns the server file descriptor that can accept() new connections.
 * 
 * @return server_fd - File descriptor for the listening server socket
 */
int setup_server() {
    int server_fd;
    
    // 1. Create TCP socket
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        // AF_INET = IPv4, SOCK_STREAM = TCP
        die("socket");  // die() prints error message with errno and exits
    }
    
    // 2. Set SO_REUSEADDR to avoid "Address already in use" errors
    // This allows immediate reuse of the port after server restart
    int reuse = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        die("setsockopt");
    }
    
    // 3. Configure server address structure
    struct sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;  // IPv4
    
    // Convert port from host byte order to network byte order
    // Network uses big-endian, host (x86) uses little-endian
    // htons = "host to network short" (16-bit conversion)
    serverAddr.sin_port = htons(redis::GlobalConfig.port);
    
    // INADDR_ANY = bind to all available network interfaces (0.0.0.0)
    // This allows connections from any IP address
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    
    // 4. Bind socket to the address and port
    if (bind(server_fd, (const sockaddr *)&serverAddr, sizeof(serverAddr)) == -1) {
        die("bind");
    }
    
    // 5. Start listening for connections
    // SOMAXCONN = maximum pending connections queue size
    if (listen(server_fd, SOMAXCONN) == -1) {
        die("listen");
    }

    std::cout << "Server listening on port: " << redis::GlobalConfig.port << std::endl;
    return server_fd;
}

/**
 * MAIN CLIENT HANDLING LOOP
 * =========================
 * Accepts new client connections and spawns a thread for each one.
 * This runs indefinitely until the server is stopped.
 * 
 * @param server_fd - The listening server socket file descriptor
 */
void handle_clients(int server_fd) {
    
    // Keep track of all client threads
    std::vector<std::thread> client_threads;

    // Main server loop - accept connections forever
    while (true) {
        // Prepare to receive client connection info
        struct sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);
        int client_fd;
        
        // Accept next pending connection (blocks until client connects)
        if ((client_fd = accept(server_fd, (struct sockaddr *)&clientAddr, &clientAddrLen)) < 0) {
            die("accept");
        }
        
        // Spawn new thread to handle this client
        // Each client gets its own thread for concurrent processing
        client_threads.emplace_back(handle_client, client_fd);
        
        // Note: In production, you'd want to limit the number of threads
        // and use a thread pool to avoid resource exhaustion
    }
    
    // Wait for all client threads to complete (this code never executes
    // in practice since the while loop is infinite)
    for (auto& thread : client_threads) {
        thread.join();
    }
}

/**
 * MAIN ENTRY POINT
 * ================
 * Initializes the Redis server and starts processing clients.
 * 
 * Startup sequence:
 * 1. Read configuration from config.json
 * 2. Restore previous state from disk (if available)
 * 3. Start background snapshot thread
 * 4. Set up server socket
 * 5. Begin accepting client connections
 */
int main() {

    // 1. Load configuration from config.json
    if (!redis::read_config()) {
        std::cout << "Unable to read config\n" 
                  << "Please ensure config.json exist and is correctly setup"
                  << std::endl;
        return 0;
    }

    // 2. Try to restore previous state from state.json
    if (!RedisStore::getInstance().restore()) {
        std::cout << "State restoral failed! Continuing with empty state..." << std::endl;
    } else {
        std::cout << "Previous state restored!" << std::endl;
    }

    // 3. Start background thread for periodic data snapshots
    std::thread snapshot_thread(periodic_snapshot);

    // 4. Set up main server socket and start accepting clients
    int server_fd = setup_server();    
    handle_clients(server_fd);  // This runs forever
    
    // Cleanup (never reached in practice):
    if (close(server_fd)) {
        die("close");
    }

    snapshot_thread.join();
    RedisStore::delInstance();
}
