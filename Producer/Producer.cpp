#include "../Common/Protocol.h"

const char CONNECTION_LOST[] = "Connection to broker lost.\n";

static uint64_t currentTime() {
    FILETIME time;
    GetSystemTimePreciseAsFileTime(&time);
    return ((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

static bool sendMessage(SOCKET broker, const char* text, const char* priority, Packet* response) {
    SendRequest request = {};
    strncpy_s(request.text, text, _TRUNCATE);
    strncpy_s(request.priority, priority, _TRUNCATE);
    request.sentAt = currentTime();
    return sendPacket(broker, PACKET_SEND, &request) && recvPacket(broker, response);
}

static bool sendOne(SOCKET broker) {
    char text[MAX_TEXT];
    char priority[MAX_PRIORITY_TEXT];
    if (!readLine("Text: ", text, sizeof(text))) return false;
    if (!readLine("Priority (LOW, MEDIUM, HIGH or empty): ", priority, sizeof(priority))) return false;

    Packet response;
    if (!sendMessage(broker, text, priority, &response)) {
        printf(CONNECTION_LOST);
        return false;
    }
    if (response.header.type == PACKET_ACCEPTED) {
        printf("Accepted: #%u [%s]\n", response.body.accepted.id, priorityName(response.body.accepted.priority));
    }
    else if (response.header.type == PACKET_REJECTED) {
        printf("Rejected: %s\n", response.body.rejected.reason);
    }
    return true;
}

static bool sendRandom(SOCKET broker) {
    const char* const priorities[] = { "", "LOW", "MEDIUM", "HIGH" };
    char line[16];
    if (!readLine("Count: ", line, sizeof(line))) return false;

    int count = atoi(line);
    int accepted[PRIORITY_COUNT] = {};
    int rejected = 0;
    ULONGLONG start = GetTickCount64();
    for (int i = 1; i <= count; i++) {
        char text[MAX_TEXT];
        sprintf_s(text, "random message %d", i);
        Packet response;
        if (!sendMessage(broker, text, priorities[rand() % 4], &response)) {
            printf(CONNECTION_LOST);
            return false;
        }
        if (response.header.type == PACKET_ACCEPTED && response.body.accepted.priority < PRIORITY_COUNT) {
            accepted[response.body.accepted.priority]++;
        }
        else {
            rejected++;
        }
    }

    int total = accepted[PRIORITY_LOW] + accepted[PRIORITY_MEDIUM] + accepted[PRIORITY_HIGH];
    printf("Accepted %d, rejected %d in %llu ms\n", total, rejected, GetTickCount64() - start);
    for (int i = PRIORITY_HIGH; i >= PRIORITY_LOW; i--) {
        printf("  %-8s%d\n", priorityName((uint8_t)i), accepted[i]);
    }
    return true;
}

static void runMenu(SOCKET broker) {
    char choice[8];
    bool running = true;
    while (running) {
        printf("\n1. Send message\n2. Send N random messages\n0. Exit\n");
        if (!readLine("> ", choice, sizeof(choice)) || strcmp(choice, "0") == 0) return;
        if (strcmp(choice, "1") == 0) running = sendOne(broker);
        else if (strcmp(choice, "2") == 0) running = sendRandom(broker);
        else printf("Unknown option\n");
    }
}

int main(int argc, char* argv[]) {
    const char* address = argc > 1 ? argv[1] : DEFAULT_ADDRESS;
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup failed\n");
        return 1;
    }

    SOCKET broker = connectToBroker(address);
    if (broker == INVALID_SOCKET) {
        printf("Cannot connect to broker at %s\n", address);
        WSACleanup();
        return 1;
    }
    printf("Connected to broker at %s\n", address);

    srand(GetCurrentProcessId());
    runMenu(broker);

    closesocket(broker);
    WSACleanup();
    return 0;
}
