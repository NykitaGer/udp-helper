#include <stdio.h>
#include <process.h>
#include "protocols/udp.h"

#pragma comment(lib, "Ws2_32.lib")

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

    FILE* file;
    file = fopen("input.txt", "rb");

    fseek(file, 0, SEEK_END);
    size_t file_size = ftell(file);
    printf("File size: %zu\n", file_size);
    rewind(file);
    
    char* data = malloc(file_size + 1);
    size_t bytes_read = fread(data, 1, file_size, file);
    data[bytes_read] = '\0';

    fclose(file);
    udp_send_data(data, bytes_read, inet_addr("127.0.0.1"), port);
    
    WaitForSingleObject(thread, INFINITE);

    CloseHandle(thread);
    WSACleanup();

    return 0;
}