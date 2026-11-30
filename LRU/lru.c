#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIN_CAPACITY 1
#define MAX_CAPACITY 1000
#define BUCKET_COUNT 2003
#define MAX_COMMAND_LENGTH 32
#define MAX_DATA_LENGTH 100

typedef struct Node {
    int key;
    char data[MAX_DATA_LENGTH];
    struct Node *prev;
    struct Node *next;
} Node;

typedef struct HashEntry {
    int key;
    Node *node;
    struct HashEntry *next;
} HashEntry;

typedef struct {
    int capacity;
    int size;
    Node *head;
    Node *tail;
    HashEntry **buckets;
} LRUCache;

/* ---------- Utility ---------- */

int isValidData(const char *value) {
    return value != NULL && strlen(value) < MAX_DATA_LENGTH;
}

/* ---------- HashMap ---------- */

int hashIndex(int key) {
    return ((key % BUCKET_COUNT) + BUCKET_COUNT) % BUCKET_COUNT;
}

Node *hashGet(const LRUCache *cache, int key) {
    HashEntry *entry = cache->buckets[hashIndex(key)];
    while (entry != NULL) {
        if (entry->key == key) {
            return entry->node;
        }
        entry = entry->next;
    }
    return NULL;
}

int hashInsert(LRUCache *cache, int key, Node *node) {
    int index = hashIndex(key);
    HashEntry *entry = malloc(sizeof(HashEntry));
    if (entry == NULL) {
        return 0;
    }
    entry->key = key;
    entry->node = node;
    entry->next = cache->buckets[index];
    cache->buckets[index] = entry;
    return 1;
}

void hashRemove(LRUCache *cache, int key) {
    int index = hashIndex(key);
    HashEntry *current = cache->buckets[index];
    HashEntry *previous = NULL;

    while (current != NULL) {
        if (current->key == key) {
            if (previous == NULL) {
                cache->buckets[index] = current->next;
            } else {
                previous->next = current->next;
            }
            free(current);
            return;
        }
        previous = current;
        current = current->next;
    }
}

/* ---------- Queue (Doubly Linked List) ---------- */

void detachNode(LRUCache *cache, Node *node) {
    if (node->prev != NULL) {
        node->prev->next = node->next;
    } else {
        cache->head = node->next;
    }

    if (node->next != NULL) {
        node->next->prev = node->prev;
    } else {
        cache->tail = node->prev;
    }

    node->prev = NULL;
    node->next = NULL;
}

void insertAtHead(LRUCache *cache, Node *node) {
    node->prev = NULL;
    node->next = cache->head;

    if (cache->head != NULL) {
        cache->head->prev = node;
    }
    cache->head = node;

    if (cache->tail == NULL) {
        cache->tail = node;
    }
}

void moveToHead(LRUCache *cache, Node *node) {
    if (cache->head == node) {
        return;
    }
    detachNode(cache, node);
    insertAtHead(cache, node);
}

void evictLeastRecentlyUsed(LRUCache *cache) {
    Node *lruNode = cache->tail;
    if (lruNode == NULL) {
        return;
    }
    detachNode(cache, lruNode);
    hashRemove(cache, lruNode->key);
    free(lruNode);
    cache->size--;
}

/* ---------- Cache Operations ---------- */

LRUCache *createCache(int capacity) {
    if (capacity < MIN_CAPACITY || capacity > MAX_CAPACITY) {
        return NULL;
    }

    LRUCache *cache = malloc(sizeof(LRUCache));
    if (cache == NULL) {
        return NULL;
    }

    cache->buckets = calloc(BUCKET_COUNT, sizeof(HashEntry *));
    if (cache->buckets == NULL) {
        free(cache);
        return NULL;
    }

    cache->capacity = capacity;
    cache->size = 0;
    cache->head = NULL;
    cache->tail = NULL;
    return cache;
}

const char *get(LRUCache *cache, int key) {
    Node *node = hashGet(cache, key);
    if (node == NULL) {
        return NULL;
    }
    moveToHead(cache, node);
    return node->data;
}

void put(LRUCache *cache, int key, const char *value) {
    if (!isValidData(value)) {
        printf("Data too long (max %d characters)\n", MAX_DATA_LENGTH - 1);
        return;
    }

    Node *node = hashGet(cache, key);

    if (node != NULL) {
        strcpy(node->data, value);
        moveToHead(cache, node);
        return;
    }

    node = malloc(sizeof(Node));
    if (node == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        return;
    }

    node->key = key;
    strcpy(node->data, value);
    node->prev = NULL;
    node->next = NULL;

    if (!hashInsert(cache, key, node)) {
        free(node);
        fprintf(stderr, "Memory allocation failed\n");
        return;
    }

    insertAtHead(cache, node);
    cache->size++;

    if (cache->size > cache->capacity) {
        evictLeastRecentlyUsed(cache);
    }
}

void freeCache(LRUCache *cache) {
    if (cache == NULL) {
        return;
    }

    Node *current = cache->head;
    while (current != NULL) {
        Node *next = current->next;
        free(current);
        current = next;
    }

    for (int index = 0; index < BUCKET_COUNT; index++) {
        HashEntry *entry = cache->buckets[index];
        while (entry != NULL) {
            HashEntry *next = entry->next;
            free(entry);
            entry = next;
        }
    }

    free(cache->buckets);
    free(cache);
}

/* ---------- Input Handling ---------- */

void discardRestOfLine(void) {
    int character;
    while ((character = getchar()) != '\n' && character != EOF) {
    }
}

int main(void) {
    LRUCache *cache = NULL;
    char command[MAX_COMMAND_LENGTH];
    char data[MAX_DATA_LENGTH];
    int value;

    while (scanf("%31s", command) == 1) {
        if (strcmp(command, "exit") == 0) {
            break;
        }

        if (strcmp(command, "createCache") == 0) {
            if (scanf("%d", &value) != 1) {
                printf("Invalid input\n");
                discardRestOfLine();
                continue;
            }
            if (value < MIN_CAPACITY || value > MAX_CAPACITY) {
                printf("Capacity must be between %d and %d\n", MIN_CAPACITY, MAX_CAPACITY);
                continue;
            }
            freeCache(cache);
            cache = createCache(value);
            if (cache == NULL) {
                fprintf(stderr, "Memory allocation failed\n");
                return 1;
            }
        } else if (strcmp(command, "put") == 0) {
            if (scanf("%d %99s", &value, data) != 2) {
                printf("Invalid input\n");
                discardRestOfLine();
                continue;
            }
            if (cache == NULL) {
                printf("Cache not created\n");
                continue;
            }
            put(cache, value, data);
        } else if (strcmp(command, "get") == 0) {
            if (scanf("%d", &value) != 1) {
                printf("Invalid input\n");
                discardRestOfLine();
                continue;
            }
            if (cache == NULL) {
                printf("Cache not created\n");
                continue;
            }
            const char *result = get(cache, value);
            printf("%s\n", result != NULL ? result : "NULL");
        } else {
            printf("Invalid command\n");
            discardRestOfLine();
        }
    }

    freeCache(cache);
    return 0;
}