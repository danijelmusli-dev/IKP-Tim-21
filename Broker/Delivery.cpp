#include "Broker.h"

bool handleReceive(ClientSession* session) {
    return sendRejection(session->socket, "RECEIVE is not implemented");
}

bool handleAck(ClientSession* session, const Packet* packet) {
    UNREFERENCED_PARAMETER(packet);
    return sendRejection(session->socket, "ACK is not implemented");
}

bool handleStatus(ClientSession* session) {
    return sendRejection(session->socket, "QUEUE_STATUS is not implemented");
}

void releasePending(ClientSession* session) {
    UNREFERENCED_PARAMETER(session);
}
