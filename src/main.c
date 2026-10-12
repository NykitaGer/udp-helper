#include <stdio.h>
#include <process.h>
#include "protocols/udp.h"

#pragma comment(lib, "Ws2_32.lib");

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        printf("WSAStartup failed\n");
        return 1;
    }

    uint16_t port = DEFAULT_PORT;
    HANDLE thread = (HANDLE)_beginthreadex(NULL, 0, udp_get_data, &port, 0, NULL);
    if (thread == NULL) {
        printf("Failed to create thread\n");
        return 1;
    }

    WaitForSingleObject(thread, 500);

    char* data = "Benjamin is calling!";
    size_t data_len = strlen(data) + 1;
    udp_send_data(data, data_len, inet_addr("127.0.0.1"), port);
    
    WaitForSingleObject(thread, INFINITE);

    CloseHandle(thread);
    WSACleanup();

    return 0;
}