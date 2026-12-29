// OpenMKZero port: what the trials need of the system: catching a crash or an endless loop, a process of
// their own, and a list of files. Apart from trials.cpp because the game has functions called sleep and kill as well.
#ifndef _WIN32
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>
#include "nothing.h"

extern char __executable_start;
static void (*fault_handler)(int);
unsigned long host_fault_at;                           // in the program's file, for addr2line
bool host_empty_allowed;                               // in a trial of the native version, as in the player
static void caught_one(int number, siginfo_t *what, void *context) {
    if (number == SIGSEGV && host_empty_allowed && nothing_answers(context, what->si_addr)) return;
#ifdef __x86_64__
    host_fault_at = (unsigned long)((ucontext_t *)context)->uc_mcontext.gregs[REG_RIP] - (unsigned long)&__executable_start;
#endif
    fault_handler(number);
}
void host_catch(void (*fault)(int)) {
    static char stack[65536];
    fault_handler = fault;
    stack_t alternate = {};
    alternate.ss_sp = stack;
    alternate.ss_size = sizeof stack;
    sigaltstack(&alternate, nullptr);
    struct sigaction action = {};
    action.sa_sigaction = caught_one;
    action.sa_flags = SA_NODEFER | SA_ONSTACK | SA_SIGINFO;
    const int caught[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGALRM};
    for (int s : caught) sigaction(s, &action, nullptr);
}

void host_alarm(unsigned seconds) { alarm(seconds); }
bool host_was_alarm(int number) { return number == SIGALRM; }
void host_die(int number) { signal(number, SIG_DFL); raise(number); }

// Memory that a child shares, and something done in a child. The answer is the signal that ended it, or 0.
void *host_shared(unsigned long size) {
    void *made = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    return made == MAP_FAILED ? nullptr : made;
}
int host_apart(void (*what)(unsigned), unsigned n) {
    fflush(stdout);
    pid_t child = fork();
    if (!child) { what(n); fflush(stdout); _exit(0); }
    int status = 0;
    if (child < 0) { what(n); return 0; }
    waitpid(child, &status, 0);
    return WIFSIGNALED(status) ? WTERMSIG(status) : 0;
}

unsigned host_files(const char *folder, const char *ending, char **names, unsigned room) {
    unsigned count = 0;
    DIR *d = opendir(folder);
    while (dirent *e = d ? readdir(d) : nullptr)
        if (strstr(e->d_name, ending) && count < room) names[count++] = strdup(e->d_name);
    if (d) closedir(d);
    qsort(names, count, sizeof *names, [](const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); });
    return count;
}
#else
unsigned long host_fault_at;
bool host_empty_allowed;
void host_catch(void (*)(int)) {}
void host_alarm(unsigned) {}
bool host_was_alarm(int) { return false; }
void host_die(int) {}
void *host_shared(unsigned long) { return nullptr; }
int host_apart(void (*what)(unsigned), unsigned n) { what(n); return 0; }
unsigned host_files(const char *, const char *, char **, unsigned) { return 0; }
#endif
