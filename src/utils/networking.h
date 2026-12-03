#ifndef NETWORKING_H
#define NETWORKING_H

#include <stdint.h>

typedef struct Networking Networking;

Networking* networking_start(uint16_t port);
void networking_stop(Networking* networking);

#endif
