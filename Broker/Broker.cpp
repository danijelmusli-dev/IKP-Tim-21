#include "Broker.h"

const int MAX_CLIENTS = 64;

struct ClientSlot {
    SOCKET socket;
    HANDLE thread;
};

static PriorityQueue queue;
static ClientSlot slots[MAX_CLIENTS];
static CRITICAL_SECTION slotsLock;
static HANDLE stopEvent;

static bool parsePriority(const char* text, uint8_t* priority) {
    if (text[0] == '\0') {
        *priority = PRIORITY_LOW;
        return true;
    }
    for (uint8_t i = 0; i < PRIORITY_COUNT; i++) {
        if (_stricmp(text, priorityName(i)) == 0) {
            *priority = i;
            return true;
        }
    }
    return false;
}

static bool rejectMessage(SOCKET socket, const char* reason) {
    printf("Rejected: %s\n", reason);
    return sendRejection(socket, reason);
}

static bool handleSend(ClientSession* session, const SendRequest* request) {
    Message message = {};
    if (!parsePriority(request->priority, &message.priority)) {
        char reason[MAX_REASON];
        sprintf_s(reason, "Invalid priority '%s'. Allowed: LOW, MEDIUM, HIGH", request->priority);
        return rejectMessage(session->socket, reason);
    }
    if (request->text[0] == '\0') return rejectMessage(session->socket, "Message text is empty");

    message.sentAt = request->sentAt;
    strcpy_s(message.text, request->text);
    uint32_t id = queuePush(session->queue, &message);
    if (id == 0) return rejectMessage(session->socket, "Queue is full");

    printf("Accepted #%u [%s]\n", id, priorityName(message.priority));
    SendResult result = { id, message.priority };
    return sendPacket(session->socket, PACKET_ACCEPTED, &result);
}

static bool handlePacket(ClientSession* session, const Packet* packet) {
    switch (packet->header.type) {
    case PACKET_SEND: return handleSend(session, &packet->body.send);
    case PACKET_RECEIVE: return handleReceive(session);
    case PACKET_ACK: return handleAck(session, packet);
    case PACKET_QUEUE_STATUS: return handleStatus(session);
    default: return false;
    }
}

static void closeSlotSocket(ClientSlot* slot) {
    EnterCriticalSection(&slotsLock);
    if (slot->socket != INVALID_SOCKET) {
        closesocket(slot->socket);
        slot->socket = INVALID_SOCKET;
    }
    LeaveCriticalSection(&slotsLock);
}

static DWORD WINAPI clientThread(LPVOID param) {
    ClientSlot* slot = (ClientSlot*)param;
    ClientSession session = { slot->socket, stopEvent, &queue, 0 };
    Packet packet;

    printf("Client connected\n");
    while (recvPacket(session.socket, &packet) && handlePacket(&session, &packet)) {}
    releasePending(&session);

    closeSlotSocket(slot);
    printf("Client disconnected\n");
    return 0;
}

static ClientSlot* findFreeSlot() {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (slots[i].thread == NULL) return &slots[i];
        if (WaitForSingleObject(slots[i].thread, 0) == WAIT_OBJECT_0) {
            CloseHandle(slots[i].thread);
            slots[i].thread = NULL;
            return &slots[i];
        }
    }
    return NULL;
}

static void startClient(SOCKET client) {
    ClientSlot* slot = findFreeSlot();
    if (slot == NULL) {
        printf("Client refused: server is full\n");
        closesocket(client);
        return;
    }
    slot->socket = client;
    slot->thread = CreateThread(NULL, 0, clientThread, slot, 0, NULL);
    if (slot->thread == NULL) {
        printf("CreateThread failed: %lu\n", GetLastError());
        slot->socket = INVALID_SOCKET;
        closesocket(client);
    }
}

static DWORD WINAPI acceptThread(LPVOID param) {
    SOCKET listener = *(SOCKET*)param;
    while (true) {
        SOCKET client = accept(listener, NULL, NULL);
        if (client != INVALID_SOCKET) startClient(client);
        else if (WSAGetLastError() != WSAECONNRESET) return 0;
    }
}

static SOCKET openListener() {
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) {
        printf("Cannot create socket: %d\n", WSAGetLastError());
        return INVALID_SOCKET;
    }

    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(BROKER_PORT);
    address.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (sockaddr*)&address, sizeof(address)) == SOCKET_ERROR ||
        listen(listener, SOMAXCONN) == SOCKET_ERROR) {
        printf("Cannot listen on port %u: %d\n", BROKER_PORT, WSAGetLastError());
        closesocket(listener);
        return INVALID_SOCKET;
    }
    return listener;
}

static void stopClients() {
    for (int i = 0; i < MAX_CLIENTS; i++) closeSlotSocket(&slots[i]);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (slots[i].thread == NULL) continue;
        WaitForSingleObject(slots[i].thread, INFINITE);
        CloseHandle(slots[i].thread);
    }
}

static void waitForQuit() {
    char line[16];
    printf("Broker is listening on port %u. Type q to quit.\n", BROKER_PORT);
    while (readLine("", line, sizeof(line)) && _stricmp(line, "q") != 0) {}
}

int main() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup failed\n");
        return 1;
    }

    InitializeCriticalSection(&slotsLock);
    for (int i = 0; i < MAX_CLIENTS; i++) slots[i].socket = INVALID_SOCKET;

    stopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (stopEvent == NULL || !queueInit(&queue)) {
        printf("Initialization failed: %lu\n", GetLastError());
        return 1;
    }

    SOCKET listener = openListener();
    if (listener == INVALID_SOCKET) return 1;

    HANDLE acceptor = CreateThread(NULL, 0, acceptThread, &listener, 0, NULL);
    if (acceptor == NULL) {
        printf("CreateThread failed: %lu\n", GetLastError());
        return 1;
    }

    waitForQuit();

    SetEvent(stopEvent);
    closesocket(listener);
    WaitForSingleObject(acceptor, INFINITE);
    CloseHandle(acceptor);
    stopClients();

    queueDestroy(&queue);
    CloseHandle(stopEvent);
    DeleteCriticalSection(&slotsLock);
    WSACleanup();
    printf("Broker stopped\n");
    return 0;
}
