#ifndef FILE_OPS_H
#define FILE_OPS_H

#include "whisper64.h"

// File operations
void file_clock_boot(void);
void save_file(void);
void new_file(void);

// Directory operations
void load_directory(void);
void show_directory(void);

// Drive selection
void select_drive(void);

// src/conv/basic_zp.S: close files, then BASIC or the cartridge menu
void tool_exit_ready(unsigned char device) __attribute__((noreturn));

#endif // FILE_OPS_H