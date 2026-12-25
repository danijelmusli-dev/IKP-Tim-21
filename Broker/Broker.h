#pragma once

#include "../Common/Protocol.h"

const int MAX_QUEUE_SIZE = 100000;

struct QueueNode {
    Message message;
    bool inFlight;
    QueueNode* prev;
    QueueNode* next;
};

struct QueueList {
    QueueNode* head;
    QueueNode* tail;
};

struct PriorityQueue {
    QueueList lists[PRIORITY_COUNT];
    QueueStatus status;
    int size;
    uint32_t lastId;
    CRITICAL_SECTION lock;
    HANDLE readySemaphore;
};

struct ClientSession {
    SOCKET socket;
    HANDLE stopEvent;
    PriorityQueue* queue;
    uint32_t pendingId;
};

bool queueInit(PriorityQueue* queue);
void queueDestroy(PriorityQueue* queue);
uint32_t queuePush(PriorityQueue* queue, const Message* message);
bool queueTake(PriorityQueue* queue, HANDLE stopEvent, Message* message);
bool queueAck(PriorityQueue* queue, uint32_t id);
void queueRequeue(PriorityQueue* queue, uint32_t id);
void queueGetStatus(PriorityQueue* queue, QueueStatus* status);

bool handleReceive(ClientSession* session);
bool handleAck(ClientSession* session, const Packet* packet);
bool handleStatus(ClientSession* session);
void releasePending(ClientSession* session);
