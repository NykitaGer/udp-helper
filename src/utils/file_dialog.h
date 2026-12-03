#ifndef FILE_DIALOG_H
#define FILE_DIALOG_H

#include <stddef.h>
#include <windows.h>

int open_file_dialog(char* out, int* out_size, void* owner_hxnd);
int read_file(const char* file_path, char** data_out, size_t* size_out);

#endif