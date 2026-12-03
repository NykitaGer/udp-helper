#include "file_dialog.h"
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

int open_file_dialog(char* out, int* out_size, void* owner_hwnd) {
    if (out == NULL || out_size == NULL || *out_size <= 0) {
        return 0;
    }

    out[0] = '\0';

    OPENFILENAMEA ofn = { 0 };
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner_hwnd;
    ofn.lpstrFile = out;
    ofn.nMaxFile = *out_size;
    ofn.lpstrFilter = "All Files\0*.*\0\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    return GetOpenFileNameA(&ofn);
}

int read_file(const char* file_path, char** data_out, size_t* size_out) {
    if (file_path == NULL || file_path[0] == '\0' || data_out == NULL || size_out == NULL) {
        return 0;
    }

    *data_out = NULL;
    *size_out = 0;

    FILE* file = fopen(file_path, "rb");
    if (file == NULL) {
        perror("Failed to open selected file");
        return 0;
    }

    if (_fseeki64(file, 0, SEEK_END) != 0) {
        perror("Failed to seek selected file");
        fclose(file);
        return 0;
    }

    __int64 file_size = _ftelli64(file);
    if (file_size < 0 || (uint64_t)file_size > SIZE_MAX - 1) {
        fprintf(stderr, "Selected file is too large to read\n");
        fclose(file);
        return 0;
    }

    if (_fseeki64(file, 0, SEEK_SET) != 0) {
        perror("Failed to rewind selected file");
        fclose(file);
        return 0;
    }

    size_t expected_size = (size_t)file_size;
    char* data = malloc(expected_size + 1);
    if (data == NULL) {
        fprintf(stderr, "Failed to allocate memory for selected file\n");
        fclose(file);
        return 0;
    }

    size_t bytes_read = fread(data, 1, expected_size, file);
    if (bytes_read != expected_size && ferror(file)) {
        perror("Failed to read selected file");
        free(data);
        fclose(file);
        return 0;
    }
    
    if (bytes_read != expected_size) {
        fprintf(stderr, "Selected file changed while being read\n");
        free(data);
        fclose(file);
        return 0;
    }

    data[bytes_read] = '\0';
    fclose(file);

    *data_out = data;
    *size_out = bytes_read;
    return 1;
}