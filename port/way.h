// OpenMKZero port: where a run goes, and what is written down on the way. See way.cpp.
#pragma once
#include "guest.h"

void read_way(void);                          // the settings
bool led(psx_cpu *c, u32 entry);              // before a routine: whether that was all there is to do
void port_trace(u32 process, u32 function);   // a process has had its turn
bool port_leftover(u32 at);                   // a word where the original leaves something of its registers
