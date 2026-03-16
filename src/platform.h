#ifndef PLATFORM_H
#define PLATFORM_H

#ifdef __cplusplus
extern "C" {
#endif

int platform_init(void);
void platform_shutdown(void);
int platform_poll_exit_requested(void);
void platform_sleep_ms(unsigned milliseconds);
const char* platform_last_error(void);

#ifdef __cplusplus
}
#endif

#endif
