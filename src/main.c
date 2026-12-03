#define NOGDI
#define NOUSER

#include <stdio.h>
#include <stdlib.h>
#include "protocols/udp.h"
#include "utils/networking.h"
#include "utils/file_dialog.h"

#undef PlaySound

#include <raylib.h>

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>

int main() {
    uint16_t port = DEFAULT_PORT;
    Networking* networking = networking_start(port);
    if (networking == NULL) {
        return 1;
    }

    InitWindow(800, 600, "Test");
    SetTargetFPS(60);
    GuiSetStyle(DEFAULT, TEXT_SIZE, 16);

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR)));

        int file_button = GuiButton((Rectangle){24, 76, 160, 40}, "#182# Choose File");

        if (file_button) {
            char file_name[MAX_PATH] = { 0 };
            int max_file_size = sizeof(file_name);
            void* hwnd = NULL;
            if (open_file_dialog(file_name, &max_file_size, hwnd)) {
                char* data = NULL;
                size_t file_size = 0;
                if (read_file(file_name, &data, &file_size)) {
                    udp_send_data(data, file_size, inet_addr("127.0.0.1"), port);
                    free(data);
                }
            }
        }
        EndDrawing();
    }

    CloseWindow();
    networking_stop(networking);

    return 0;
}