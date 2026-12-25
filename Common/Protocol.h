#pragma once

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "Ws2_32.lib")

const uint16_t BROKER_PORT = 20000;
const char DEFAULT_ADDRESS[] = "127.0.0.1";
const int MAX_PRIORITY_TEXT = 16;
const int MAX_TEXT = 256;
const int MAX_REASON = 128;

enum Priority : uint8_t {
    PRIORITY_LOW,
    PRIORITY_MEDIUM,
    PRIORITY_HIGH,
    PRIORITY_COUNT
};

enum PacketType : uint8_t {
    PACKET_SEND = 1,
    PACKET_ACCEPTED,
    PACKET_REJECTED,
    PACKET_RECEIVE,
    PACKET_MESSAGE,
    PACKET_ACK,
    PACKET_ACK_OK,
    PACKET_QUEUE_STATUS,
    PACKET_STATUS
};

#pragma pack(push, 1)

struct PacketHeader {
    uint8_t type;
    uint32_t length;
};

struct SendRequest {
    uint64_t sentAt;
    char priority[MAX_PRIORITY_TEXT];
    char text[MAX_TEXT];
};

struct SendResult {
    uint32_t id;
    uint8_t priority;
};

struct Rejection {
    char reason[MAX_REASON];
};

struct Message {
    uint32_t id;
    uint8_t priority;
    uint64_t sentAt;
    char text[MAX_TEXT];
};

struct AckRequest {
    uint32_t id;
};

struct QueueStatus {
    uint32_t ready[PRIORITY_COUNT];
    uint32_t inFlight[PRIORITY_COUNT];
};

union PacketBody {
    SendRequest send;
    SendResult accepted;
    Rejection rejected;
    Message message;
    AckRequest ack;
    QueueStatus status;
};

struct Packet {
    PacketHeader header;
    PacketBody body;
};

#pragma pack(pop)

inline const char* priorityName(uint8_t priority) {
    static const char* const names[PRIORITY_COUNT] = { "LOW", "MEDIUM", "HIGH" };
    return priority < PRIORITY_COUNT ? names[priority] : "UNKNOWN";
}

inline int bodyLength(uint8_t type) {
    switch (type) {
    case PACKET_SEND: return sizeof(SendRequest);
    case PACKET_ACCEPTED: return sizeof(SendResult);
    case PACKET_REJECTED: return sizeof(Rejection);
    case PACKET_MESSAGE: return sizeof(Message);
    case PACKET_ACK: return sizeof(AckRequest);
    case PACKET_STATUS: return sizeof(QueueStatus);
    case PACKET_RECEIVE:
    case PACKET_ACK_OK:
    case PACKET_QUEUE_STATUS: return 0;
    default: return -1;
    }
}

inline void convertBody(uint8_t type, PacketBody* body) {
    switch (type) {
    case PACKET_SEND:
        body->send.sentAt = htonll(body->send.sentAt);
        body->send.priority[MAX_PRIORITY_TEXT - 1] = '\0';
        body->send.text[MAX_TEXT - 1] = '\0';
        break;
    case PACKET_ACCEPTED:
        body->accepted.id = htonl(body->accepted.id);
        break;
    case PACKET_REJECTED:
        body->rejected.reason[MAX_REASON - 1] = '\0';
        break;
    case PACKET_MESSAGE:
        body->message.id = htonl(body->message.id);
        body->message.sentAt = htonll(body->message.sentAt);
        body->message.text[MAX_TEXT - 1] = '\0';
        break;
    case PACKET_ACK:
        body->ack.id = htonl(body->ack.id);
        break;
    case PACKET_STATUS:
        for (int i = 0; i < PRIORITY_COUNT; i++) {
            body->status.ready[i] = htonl(body->status.ready[i]);
            body->status.inFlight[i] = htonl(body->status.inFlight[i]);
        }
        break;
    }
}

inline bool sendAll(SOCKET socket, const char* data, int length) {
    int sent = 0;
    while (sent < length) {
        int result = send(socket, data + sent, length - sent, 0);
        if (result == SOCKET_ERROR) return false;
        sent += result;
    }
    return true;
}

inline bool recvAll(SOCKET socket, char* data, int length) {
    int received = 0;
    while (received < length) {
        int result = recv(socket, data + received, length - received, 0);
        if (result <= 0) return false;
        received += result;
    }
    return true;
}

inline bool sendPacket(SOCKET socket, PacketType type, const void* body) {
    Packet packet = {};
    int length = bodyLength(type);
    if (length > 0) memcpy(&packet.body, body, length);
    convertBody(type, &packet.body);
    packet.header.type = type;
    packet.header.length = htonl(length);
    return sendAll(socket, (const char*)&packet, sizeof(PacketHeader) + length);
}

inline bool recvPacket(SOCKET socket, Packet* packet) {
    if (!recvAll(socket, (char*)&packet->header, sizeof(PacketHeader))) return false;
    packet->header.length = ntohl(packet->header.length);
    int length = bodyLength(packet->header.type);
    if (length < 0 || packet->header.length != (uint32_t)length) return false;
    if (!recvAll(socket, (char*)&packet->body, length)) return false;
    convertBody(packet->header.type, &packet->body);
    return true;
}

inline bool sendRejection(SOCKET socket, const char* reason) {
    Rejection rejection = {};
    strncpy_s(rejection.reason, reason, _TRUNCATE);
    return sendPacket(socket, PACKET_REJECTED, &rejection);
}

inline SOCKET connectToBroker(const char* address) {
    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client == INVALID_SOCKET) return INVALID_SOCKET;

    sockaddr_in broker = {};
    broker.sin_family = AF_INET;
    broker.sin_port = htons(BROKER_PORT);
    if (inet_pton(AF_INET, address, &broker.sin_addr) != 1 ||
        connect(client, (sockaddr*)&broker, sizeof(broker)) == SOCKET_ERROR) {
        closesocket(client);
        return INVALID_SOCKET;
    }
    return client;
}

inline bool readLine(const char* prompt, char* buffer, int size) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buffer, size, stdin) == NULL) return false;
    size_t length = strcspn(buffer, "\n");
    if (buffer[length] == '\0') {
        int symbol;
        while ((symbol = getchar()) != '\n' && symbol != EOF) {}
    }
    buffer[length] = '\0';
    return true;
}
