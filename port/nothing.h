// OpenMKZero port: what stands at an empty pointer. See nothing.cpp.
#pragma once

void follow_nothing(void);                             // from now on
bool nothing_answers(void *context, void *fault);      // for a handler of signals that somebody else has
extern unsigned long nothing_followed;
