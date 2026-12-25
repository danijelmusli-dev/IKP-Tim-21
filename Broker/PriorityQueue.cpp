#include "Broker.h"

bool queueInit(PriorityQueue* queue) {
    ZeroMemory(queue, sizeof(PriorityQueue));
    return true;
}

void queueDestroy(PriorityQueue* queue) {
    UNREFERENCED_PARAMETER(queue);
}

uint32_t queuePush(PriorityQueue* queue, const Message* message) {
    UNREFERENCED_PARAMETER(message);
    return InterlockedIncrement(&queue->lastId);
}

bool queueTake(PriorityQueue* queue, HANDLE stopEvent, Message* message) {
    UNREFERENCED_PARAMETER(queue);
    UNREFERENCED_PARAMETER(stopEvent);
    UNREFERENCED_PARAMETER(message);
    return false;
}

bool queueAck(PriorityQueue* queue, uint32_t id) {
    UNREFERENCED_PARAMETER(queue);
    UNREFERENCED_PARAMETER(id);
    return false;
}

void queueRequeue(PriorityQueue* queue, uint32_t id) {
    UNREFERENCED_PARAMETER(queue);
    UNREFERENCED_PARAMETER(id);
}

void queueGetStatus(PriorityQueue* queue, QueueStatus* status) {
    *status = queue->status;
}
