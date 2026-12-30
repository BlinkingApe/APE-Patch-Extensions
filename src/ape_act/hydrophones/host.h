// What the shared files (game.c, hearing.c, estimate.c) need from the module they are built into. Each home has its own version of these.
#pragma once
#if defined(__GNUC__)
#define LIKE_PRINTF __attribute__((format(printf, 1, 2)))
#else
#define LIKE_PRINTF
#endif
void log_always(const char *fmt, ...) LIKE_PRINTF;
void log_detail(const char *fmt, ...) LIKE_PRINTF;  // only while the detailed log is on. It gives away what the crew cannot know
void log_state(const char *fmt, ...) LIKE_PRINTF;   // what is at work, with nothing wrong. A home that keeps no log unless something is wrong may drop it
int log_details(void);
// Held while the protection of the game's code is lifted, for whoever else changes code on the same page.
void lock_code(void);
void unlock_code(void);
