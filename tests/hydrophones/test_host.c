// What the shared files need from the module they are built into, for tests: no log, and a lock that is counted.
#include "host.h"
int code_locks, code_unlocks;
void log_always(const char *fmt, ...) {}
void log_detail(const char *fmt, ...) {}
void log_state(const char *fmt, ...) {}
int log_details(void) { return 0; }
void lock_code(void) { code_locks++; }
void unlock_code(void) { code_unlocks++; }
