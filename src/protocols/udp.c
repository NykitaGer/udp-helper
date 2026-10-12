#include "udp.h"
#include "../utils/checksum.h"
#include <winsock2.h>
#include <string.h>

static int try_to_send_again(udp_packet* packet, udp_ack_packet* ack_packet, SOCKET sock, 
    struct sockaddr_in* dest_addr) {

    for (int count = 0; count < DEFAULT_RETRY_COUNT; count++) {
        GetSystemTime(&packet->sent_time);

        int result = sendto(sock, (char*)packet, sizeof(*packet), 0,
        (struct sockaddr*)dest_addr, sizeof(*dest_addr));
        if (result == SOCKET_ERROR) {
            printf("retry sendto failed: %d\n", WSAGetLastError());
            continue;
        }

        struct sockaddr_in from;
        int from_len = sizeof(from);
        result = recvfrom(sock, (char*)ack_packet, sizeof(*ack_packet), 0,
        (struct sockaddr*)&from, &from_len);
        if (result == SOCKET_ERROR) {
            printf("retry recvfrom failed: %d\n", WSAGetLastError());
            continue;
        }

        return 0; // if everything went well
    }
    return -1;
}

void udp_send_data(char* data, size_t data_len, uint32_t s_address, uint16_t port) {
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        printf("Invalid recv socket: %d\n", WSAGetLastError());
        return;
    }

    DWORD timeout_ms = 2000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout_ms, sizeof(timeout_ms));

    struct sockaddr_in dest_addr;
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(port);
    dest_addr.sin_addr.s_addr = s_address;

    uint32_t len = (uint32_t)data_len;
    uint32_t checksum = compute_checksum(data, len);
    printf("checksum: %d\n", checksum);

    udp_packet_info head_info;
    head_info.about = PACKET_INFO;
    head_info.checksum = checksum;
    head_info.data_len = len;
    head_info.packets_amount = len / sizeof(udp_packet) + (len > 0) * 1;

    int result = sendto(sock, (const char*)&head_info, sizeof(head_info), 0,
        (struct sockaddr*)&dest_addr, sizeof(dest_addr));
    if (result == SOCKET_ERROR) {
        printf("sendto head info failed: %d\n", WSAGetLastError());
        closesocket(sock);
        return;
    }

    for (uint32_t i = 0; i < len; i += sizeof(udp_packet)) {
        udp_packet packet;
        packet.about = PACKET_DATA;

        if (len - i < MAX_DATA_LEN) packet.data_len = len - i;
        else packet.data_len = MAX_DATA_LEN;

        packet.checksum = checksum;
        GetSystemTime((SYSTEMTIME*)&packet.sent_time);

        memcpy(packet.data, &data[i], (size_t)packet.data_len);

        result = sendto(sock, (const char*)&packet, sizeof(packet), 0, 
            (struct sockaddr*)&dest_addr, sizeof(dest_addr));
        if (result == SOCKET_ERROR) {
            printf("sendto failed: %d\n", WSAGetLastError());
            closesocket(sock); // TODO: create a 'try one more time' logic for sending packets
            return;
        }

        struct sockaddr_in from;
        int from_len = sizeof(from);
        udp_ack_packet ack_packet;
        result = recvfrom(sock, (char*)&ack_packet, sizeof(ack_packet), 0,
            (struct sockaddr*)&from, &from_len);
        if (result == SOCKET_ERROR) {
            printf("recvfrom failed (before try): %d\n", WSAGetLastError());
            if (WSAGetLastError() == WSAETIMEDOUT) {
                result = try_to_send_again(&packet, &ack_packet, sock, &dest_addr);
                if (result != 0) {
                    printf("retry failed\n");
                    closesocket(sock);
                    return;
                }
            }
            else {
                closesocket(sock);
                return;
            }
        }
    }
    
    closesocket(sock);
}

DWORD WINAPI udp_get_data(void* arg) {
    uint16_t* port = (uint16_t*)arg;

    SOCKET receive_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (receive_socket == INVALID_SOCKET) {
        printf("Invalid receive socket: %d\n", WSAGetLastError());
        return -1;
    }

    DWORD buffer_size = 64 * 1024; // 64 KB
    setsockopt(receive_socket, SOL_SOCKET, SO_RCVBUF, (const char*)&buffer_size, sizeof(buffer_size));

    struct sockaddr_in local_addr;
    local_addr.sin_family = AF_INET;
    local_addr.sin_port = htons(*port);
    local_addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(receive_socket, (struct sockaddr*)&local_addr, sizeof(local_addr)) == SOCKET_ERROR) {
        printf("Bind failed: %d\n", WSAGetLastError());
        closesocket(receive_socket);
        return -1;
    }
 
    struct sockaddr_in sender_addr;
    int sender_addr_len = sizeof(sender_addr);

    SOCKET send_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (send_socket == INVALID_SOCKET) {
        printf("Invalid send socket: %d\n", WSAGetLastError());
        return -1;
    }

    while (TRUE) {
        udp_packet packet;
        int receive_len = recvfrom(receive_socket, (char*)&packet, sizeof(packet), 0, 
            (struct sockaddr*)&sender_addr, &sender_addr_len);
        if (receive_len == SOCKET_ERROR) {
            printf("recvfrom failed (get_data): %d\n", WSAGetLastError());
            continue;
        }

        if (packet.about == PACKET_INFO) {
            printf("Packets amount: %d\n", packet.packets_amount);
        }

        printf("Received len: %d\n", packet.data_len);
        printf("Received: %.*s\n", packet.data_len, packet.data);
        
        udp_ack_packet ack_packet;
        memcpy(&ack_packet, &packet, sizeof(ack_packet));

        int result = sendto(send_socket, &ack_packet, sizeof(ack_packet), 0,
            (struct sockaddr*)&sender_addr, sender_addr_len);
        if (result == SOCKET_ERROR) {
            printf("sendto failed: %d\n", WSAGetLastError());
            continue;
        }
    }

    closesocket(receive_socket);
}