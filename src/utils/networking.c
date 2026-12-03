#include "networking.h"
#include "../protocols/udp.h"

#include <process.h>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "Ws2_32.lib")

struct Networking {
    HANDLE receive_thread;
    uint16_t port;
};

Networking* networking_start(uint16_t port) {
    Networking* networking = malloc(sizeof(*networking));
    if (networking == NULL) {
        printf("Failed to allocate networking state\n");
        return NULL;
    }

    networking->port = port;

    WSADATA wsa_data;
    int result = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (result != 0) {
        printf("WSAStartup failed: %d\n", result);
        free(networking);
        return NULL;
    }

    uintptr_t thread = _beginthreadex(NULL, 0, udp_get_data, &networking->port, 0, NULL);
    if (thread == 0) {
        printf("Failed to create receive thread\n");
        WSACleanup();
        free(networking);
        return NULL;
    }

    networking->receive_thread = (HANDLE)thread;

    if (WaitForSingleObject(networking->receive_thread, 500) == WAIT_FAILED) {
        printf("Failed to wait for receive thread startup\n");
        networking_stop(networking);
        return NULL;
    }

    return networking;
}

void networking_stop(Networking* networking) {
    if (networking == NULL) {
        return;
    }

    CloseHandle(networking->receive_thread);
    WSACleanup();
    free(networking);
}
