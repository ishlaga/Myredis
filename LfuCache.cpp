#include <unordered_map>
using namespace std;
#include <unordered_map>
using namespace std;

class LFUCache {
public:
    class Node {
    public:
        int key, value, freq;
        Node* next;
        Node* prev;
        
        Node(int k, int v, int f): key(k), value(v), freq(f), prev(nullptr), next(nullptr) {}
    };
    
    class freqlist {
    public:
        Node* head;
        Node* tail;
        int size;
        
        freqlist() : size(0) {
            head = new Node(0, 0, 0);
            tail = new Node(0, 0, 0);
            head->next = tail;
            tail->prev = head;
        }
        
        void deletenode(Node* node) {
            node->prev->next = node->next;
            node->next->prev = node->prev;
            size--;
        }
        
        void insertatHead(Node* node) {
            Node* temp_node = head->next;
            head->next = node;
            node->prev = head;
            node->next = temp_node;
            temp_node->prev = node;
            size++;
        }
        
        // Remove and return the last node (least recently used in this freq)
        Node* removeLast() {
            if (size == 0) return nullptr;
            Node* lastNode = tail->prev;
            deletenode(lastNode);
            return lastNode;
        }
        
        bool isempty() {
            return size == 0;
        }
    };
    
private:
    int capacity;
    int minFreq;  // Track minimum frequency
    
    unordered_map<int, Node*> keytonode;
    unordered_map<int, freqlist*> freqtolist;
    
    void updateFreq(Node* node) {
        int oldFreq = node->freq;
        int newFreq = oldFreq + 1;
        
        // Remove from old frequency list
        freqtolist[oldFreq]->deletenode(node);
        
        // If old freq list becomes empty and it was minFreq, update minFreq
        if (freqtolist[oldFreq]->isempty() && oldFreq == minFreq) {
            minFreq = newFreq;
        }
        
        // Update node frequency
        node->freq = newFreq;
        
        // Create new freq list if doesn't exist
        if (freqtolist.find(newFreq) == freqtolist.end()) {
            freqtolist[newFreq] = new freqlist();
        }
        
        // Insert into new frequency list
        freqtolist[newFreq]->insertatHead(node);
    }
    
public:
    LFUCache(int capacity): capacity(capacity), minFreq(1) {}
    
    int get(int key) {
        if(keytonode.find(key)!= keytonode.end()){
           Node* currnode = keytonode[key];
            updateFreq(currnode);
            return currnode->value;
        }

        return -1;

        

    }
    
    void put(int key, int value) {


        // if the key already exists
        if(keytonode.find(key) != keytonode.end()){
            Node* currnode = keytonode[key];
            currnode->value = value;
            updateFreq(currnode);
            return;
        }

        if(keytonode.size() == capacity){
            Node* last = freqtolist[minFreq]->removeLast();
            int key = last->key;
            keytonode.erase(key);
            delete last;     
        }

        Node* newnode = new Node(key, value, 1);
        keytonode[key] = newnode;

        minFreq = 1;

        if(freqtolist[minFreq]== nullptr){
            freqtolist[minFreq] = new freqlist();
        }

        freqtolist[minFreq]->insertatHead(newnode);

    }
};