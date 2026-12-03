#include "udp.h"
#include "../utils/checksum.h"
#include <winsock2.h>
#include <stdio.h>
#include <stdbool.h>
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
    size_t packet_count = data_len / MAX_DATA_LEN + (data_len % MAX_DATA_LEN != 0);
    if ((data == NULL && data_len != 0) || packet_count > UINT16_MAX) {
        fprintf(stderr, "File is invalid or too large to send over UDP\n");
        return;
    }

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

    udp_packet p_info = { 0 };
    p_info.about = PACKET_INFO;
    p_info.checksum = checksum;
    p_info.data_len = len;
    p_info.packets_amount = (uint16_t)packet_count;
    char name[MAX_FILE_NAME] = "benjamin.txt";
    memcpy(p_info.data, name, sizeof(name));

    int result = sendto(sock, (const char*)&p_info, sizeof(p_info), 0,
        (struct sockaddr*)&dest_addr, sizeof(dest_addr));
    if (result == SOCKET_ERROR) {
        printf("sendto head info failed: %d\n", WSAGetLastError());
        closesocket(sock);
        return;
    }

    struct sockaddr_in from;
    int from_len = sizeof(from);
    udp_ack_packet ack_info;
    result = recvfrom(sock, (char*)&ack_info, sizeof(ack_info), 0,
        (struct sockaddr*)&from, &from_len);
    if (result == SOCKET_ERROR) {
        printf("recvfrom failed while getting info ack: %d\n", WSAGetLastError());
        closesocket(sock);
        return;
    }

    for (uint32_t i = 0; i < len; i += MAX_DATA_LEN) {
        udp_packet packet = { 0 };
        packet.about = PACKET_DATA;
        packet.sec_num = i / MAX_DATA_LEN;

        if (len - i < MAX_DATA_LEN) packet.data_len = len - i;
        else packet.data_len = MAX_DATA_LEN;

        GetSystemTime((SYSTEMTIME*)&packet.sent_time);

        memcpy(packet.data, &data[i], (size_t)packet.data_len);

        packet.checksum = compute_checksum(packet.data, packet.data_len);

        result = sendto(sock, (const char*)&packet, sizeof(packet), 0, 
            (struct sockaddr*)&dest_addr, sizeof(dest_addr));
        if (result == SOCKET_ERROR) {
            printf("sendto failed: %d\n", WSAGetLastError());
            closesocket(sock); // TODO: create a 'try one more time' logic for sending packets
            return;
        }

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
        } else if (ack_packet.message == FAILED_DATA) {
            printf("Resending packet [%d]\n", ack_packet.sec_num);
            result = try_to_send_again(&packet, &ack_packet, sock, &dest_addr);
            if (result != 0) {
                printf("retry failed\n");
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

    bool lock = false;
    char* data;
    int data_len = 0;
    int packet_amount = 0;
    char* file_fullname = malloc(256);

    while (TRUE) {
        udp_packet packet;
        int receive_len = recvfrom(receive_socket, (char*)&packet, sizeof(packet), 0, 
            (struct sockaddr*)&sender_addr, &sender_addr_len);
        if (receive_len == SOCKET_ERROR) {
            printf("recvfrom failed (get_data): %d\n", WSAGetLastError());
            continue;
        }

        udp_ack_packet ack_packet;

        if (packet.about == PACKET_INFO) {
            if (lock) {
                printf("Thread already has another packet\n");
                // TODO: to create an array full of requests
                // if a file is proceeding, then other files infos should wait, then the program
                // should remember them
                continue;
            }
            lock = true;
            data = malloc(packet.data_len);
            data_len = packet.data_len;
            packet_amount = packet.packets_amount;
            memcpy(file_fullname, (char*)packet.data, sizeof(packet_info));
            printf("File detected: %d packets\n", packet.packets_amount);
        } else if (packet.about == PACKET_DATA && lock) {
            int index = packet.sec_num * sizeof(packet.data);
            printf("[%d] %dB\n", packet.sec_num, packet.data_len);
            memcpy(&data[index], packet.data, packet.data_len);
        }
        else {
            printf("Received (%d len): %.*s\n", packet.data_len, packet.data_len, packet.data);
        }
        
        memcpy(&ack_packet, &packet, sizeof(ack_packet));
        if (packet.about == PACKET_DATA && packet.checksum != compute_checksum(packet.data, packet.data_len)) {
            printf("Failed data %d\n", ack_packet.sec_num);
            ack_packet.message = FAILED_DATA;
        } else {
            ack_packet.message = SUCCESS_DATA;
        }

        int result = sendto(send_socket, (const char*)&ack_packet, sizeof(ack_packet), 0,
            (struct sockaddr*)&sender_addr, sender_addr_len);
        if (result == SOCKET_ERROR) {
            printf("sendto failed: %d\n", WSAGetLastError());
            continue;
        }

        if (packet.about == PACKET_DATA && packet.sec_num + 1 == packet_amount) {
            printf("All packets were collected (%d)\n", packet_amount);

            FILE* file;
            file = fopen(file_fullname, "wb");
            printf("Data len: %d\n", data_len);
            size_t bytes_written = fwrite(data, 1, data_len, file);
            printf("Bytes written: %zu\n", bytes_written);
            fclose(file);
            lock = false;
        }
    }
    
    closesocket(receive_socket);
}