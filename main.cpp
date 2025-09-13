#include <iostream>
#include <string>
#include <iomanip>
#include <chrono>
#include <random>
#include <vector>
#include <algorithm>

// Include our cache implementations
#include "LruCache.cpp"
#include "LfuCache.cpp"

using namespace std;

// Utility function to print a separator line
void printSeparator(int length = 60) {
    cout << string(length, '=') << endl;
}

// Utility function to print a header
void printHeader(const string& title) {
    printSeparator();
    cout << "  " << title << endl;
    printSeparator();
}

// Function to demonstrate LRU Cache
void demonstrateLRU() {
    printHeader("LRU Cache Demonstration");
    
    cout << "Creating LRU Cache with capacity 3..." << endl;
    LRUCache lruCache(3);
    
    cout << "\nInserting elements:" << endl;
    cout << "put(1, 100) - Insert key 1 with value 100" << endl;
    lruCache.put(1, 100);
    
    cout << "put(2, 200) - Insert key 2 with value 200" << endl;
    lruCache.put(2, 200);
    
    cout << "put(3, 300) - Insert key 3 with value 300" << endl;
    lruCache.put(3, 300);
    
    cout << "\nCache is now full. Let's access some elements:" << endl;
    cout << "get(1) = " << lruCache.get(1) << " (key 1 becomes most recently used)" << endl;
    
    cout << "\nNow inserting key 4 will evict the least recently used (key 2):" << endl;
    cout << "put(4, 400) - Insert key 4 with value 400" << endl;
    lruCache.put(4, 400);
    
    cout << "\nLet's verify what's in the cache:" << endl;
    cout << "get(1) = " << lruCache.get(1) << " (should be 100)" << endl;
    cout << "get(2) = " << lruCache.get(2) << " (should be -1, key was evicted)" << endl;
    cout << "get(3) = " << lruCache.get(3) << " (should be 300)" << endl;
    cout << "get(4) = " << lruCache.get(4) << " (should be 400)" << endl;
}

// Function to demonstrate LFU Cache
void demonstrateLFU() {
    printHeader("LFU Cache Demonstration");
    
    cout << "Creating LFU Cache with capacity 3..." << endl;
    LFUCache lfuCache(3);
    
    cout << "\nInserting elements:" << endl;
    cout << "put(1, 100) - Insert key 1 with value 100" << endl;
    lfuCache.put(1, 100);
    
    cout << "put(2, 200) - Insert key 2 with value 200" << endl;
    lfuCache.put(2, 200);
    
    cout << "put(3, 300) - Insert key 3 with value 300" << endl;
    lfuCache.put(3, 300);
    
    cout << "\nNow let's access elements to increase their frequencies:" << endl;
    cout << "get(1) = " << lfuCache.get(1) << " (key 1 frequency becomes 2)" << endl;
    cout << "get(1) = " << lfuCache.get(1) << " (key 1 frequency becomes 3)" << endl;
    cout << "get(2) = " << lfuCache.get(2) << " (key 2 frequency becomes 2)" << endl;
    
    cout << "\nNow inserting key 4 will evict the least frequently used (key 3):" << endl;
    cout << "put(4, 400) - Insert key 4 with value 400" << endl;
    lfuCache.put(4, 400);
    
    cout << "\nLet's verify what's in the cache:" << endl;
    cout << "get(1) = " << lfuCache.get(1) << " (should be 100, frequency 3)" << endl;
    cout << "get(2) = " << lfuCache.get(2) << " (should be 200, frequency 2)" << endl;
    cout << "get(3) = " << lfuCache.get(3) << " (should be -1, key was evicted)" << endl;
    cout << "get(4) = " << lfuCache.get(4) << " (should be 400, frequency 1)" << endl;
}

// Function to run performance tests
void runPerformanceTests() {
    printHeader("Performance Tests");
    
    const int testSize = 10000;
    const int cacheCapacity = 100;
    
    cout << "Testing with " << testSize << " operations on cache with capacity " << cacheCapacity << endl;
    
    // Test LRU Cache
    auto start = chrono::high_resolution_clock::now();
    LRUCache lruCache(cacheCapacity);
    
    for (int i = 0; i < testSize; i++) {
        lruCache.put(i % 200, i * 10);
        if (i % 10 == 0) {
            lruCache.get(i % 200);
        }
    }
    
    auto end = chrono::high_resolution_clock::now();
    auto lruTime = chrono::duration_cast<chrono::microseconds>(end - start);
    
    // Test LFU Cache
    start = chrono::high_resolution_clock::now();
    LFUCache lfuCache(cacheCapacity);
    
    for (int i = 0; i < testSize; i++) {
        lfuCache.put(i % 200, i * 10);
        if (i % 10 == 0) {
            lfuCache.get(i % 200);
        }
    }
    
    end = chrono::high_resolution_clock::now();
    auto lfuTime = chrono::duration_cast<chrono::microseconds>(end - start);
    
    cout << "\nPerformance Results:" << endl;
    cout << "LRU Cache: " << lruTime.count() << " microseconds" << endl;
    cout << "LFU Cache: " << lfuTime.count() << " microseconds" << endl;
    cout << "Difference: " << abs(lruTime.count() - lfuTime.count()) << " microseconds" << endl;
}

// Function to show cache comparison
void showCacheComparison() {
    printHeader("Cache Strategy Comparison");
    
    cout << setw(20) << left << "Feature" << setw(25) << "LRU Cache" << setw(25) << "LFU Cache" << endl;
    printSeparator(70);
    
    cout << setw(20) << left << "Eviction Policy" << setw(25) << "Least Recently Used" << setw(25) << "Least Frequently Used" << endl;
    cout << setw(20) << left << "Best For" << setw(25) << "Temporal locality" << setw(25) << "Access patterns" << endl;
    cout << setw(20) << left << "Complexity" << setw(25) << "O(1) operations" << setw(25) << "O(1) operations" << endl;
    cout << setw(20) << left << "Memory Overhead" << setw(25) << "Low" << setw(25) << "Medium" << endl;
    cout << setw(20) << left << "Use Cases" << setw(25) << "Web browsers, OS" << setw(25) << "Databases, CDNs" << endl;
}

// Interactive menu
void showMenu() {
    printHeader("Cache Implementation Menu");
    cout << "1. Demonstrate LRU Cache" << endl;
    cout << "2. Demonstrate LFU Cache" << endl;
    cout << "3. Run Performance Tests" << endl;
    cout << "4. Show Cache Comparison" << endl;
    cout << "5. Run All Demonstrations" << endl;
    cout << "0. Exit" << endl;
    cout << "\nEnter your choice: ";
}

int main() {
    cout << "Welcome to MyRedis Cache Implementation!" << endl;
    cout << "This program demonstrates both LRU and LFU cache strategies." << endl << endl;
    
    int choice;
    do {
        showMenu();
        cin >> choice;
        cout << endl;
        
        switch (choice) {
            case 1:
                demonstrateLRU();
                break;
            case 2:
                demonstrateLFU();
                break;
            case 3:
                runPerformanceTests();
                break;
            case 4:
                showCacheComparison();
                break;
            case 5:
                demonstrateLRU();
                cout << endl;
                demonstrateLFU();
                cout << endl;
                runPerformanceTests();
                cout << endl;
                showCacheComparison();
                break;
            case 0:
                cout << "Thank you for using MyRedis Cache Implementation!" << endl;
                break;
            default:
                cout << "Invalid choice. Please try again." << endl;
        }
        
        if (choice != 0) {
            cout << "\nPress Enter to continue...";
            cin.ignore();
            cin.get();
            cout << endl;
        }
        
    } while (choice != 0);
    
    return 0;
}
