// OpenMKZero port: what the trials need of the system: catching a crash or an endless loop, and a list of
// files. Apart from trials.cpp because the game has functions called sleep and kill as well.
#ifndef _WIN32
#include <dirent.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void host_catch(void (*fault)(int)) {
    static char stack[65536];
    stack_t alternate = {};
    alternate.ss_sp = stack;
    alternate.ss_size = sizeof stack;
    sigaltstack(&alternate, nullptr);
    struct sigaction action = {};
    action.sa_handler = fault;
    action.sa_flags = SA_NODEFER | SA_ONSTACK;
    const int caught[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGALRM};
    for (int s : caught) sigaction(s, &action, nullptr);
}

void host_alarm(unsigned seconds) { alarm(seconds); }
bool host_was_alarm(int number) { return number == SIGALRM; }
void host_die(int number) { signal(number, SIG_DFL); raise(number); }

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
void host_catch(void (*)(int)) {}
void host_alarm(unsigned) {}
bool host_was_alarm(int) { return false; }
void host_die(int) {}
unsigned host_files(const char *, const char *, char **, unsigned) { return 0; }
#endif
