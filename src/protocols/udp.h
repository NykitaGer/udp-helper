#ifndef UPD_H
#define UPD_H
#include <stdint.h>
#include <winsock2.h>

#define MAX_DATA_LEN 512

#define DEFAULT_PORT 27015
#define DEFAULT_RETRY_COUNT 3

#define SENDING_CONTINUE 1
#define SENDING_WAIT 2
#define SENDING_STOP 4

#define PACKET_INFO 1
#define PACKET_DATA 2

#pragma pack(push, 1)
typedef struct udp_packet_ {
    uint16_t about;                 // PACKET_INFO or PACKET_DATA
    uint16_t packets_amount;        // if PACKET_DATA, then it means packet_index
    uint16_t sec_num;
    uint32_t checksum;
    uint16_t data_len;
    SYSTEMTIME sent_time;             // It is SYSTEM time structre
    uint8_t  data[MAX_DATA_LEN];    // Add buffer for different messages as: file or not, file extension etc.
} udp_packet;

typedef struct udp_ack_packet_ {
    uint16_t message;               // SENDING_CONTINUE, SENDING_WAIT, SENDING_STOP
    uint16_t packets_amount;
    uint16_t sec_num;
    uint32_t checksum;
    uint16_t data_len;
    SYSTEMTIME sent_time;
} udp_ack_packet;

typedef struct udp_packet_info {
    uint16_t about;
    uint16_t packets_amount;
    uint16_t sec_num;
    uint32_t checksum;
    uint16_t data_len;
    SYSTEMTIME sent_time;
} udp_packet_info;
#pragma pack(pop)

void udp_send_data(char* data, size_t data_len, uint32_t s_address, uint16_t port);
DWORD WINAPI udp_get_data(void* arg);
void udp_send_ack(udp_packet packet, struct sockaddr_in sock_addr);
udp_packet udp_get_ack(uint32_t s_address, uint16_t port);
#endif