#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
  #include <conio.h>
#else
  #include <errno.h>
  #include <unistd.h>
  #include <termios.h>
  #include <sys/select.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PLATFORM_DEF
#define PLATFORM_DEF static inline
#endif

PLATFORM_DEF int platform_init(void);
PLATFORM_DEF void platform_shutdown(void);
PLATFORM_DEF int platform_poll_exit_requested(void);
PLATFORM_DEF void platform_sleep_ms(unsigned milliseconds);
PLATFORM_DEF const char* platform_last_error(void);

#ifdef __cplusplus
}
#endif

/*
 * Header-only implementation
 */

PLATFORM_DEF char* platform__last_error_buffer(void) {
  static char buffer[512];
  return buffer;
}

PLATFORM_DEF void platform__set_error(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(platform__last_error_buffer(), 512u, fmt, args);
  va_end(args);
}

PLATFORM_DEF const char* platform_last_error(void) {
  return platform__last_error_buffer();
}

PLATFORM_DEF void platform_sleep_ms(unsigned milliseconds) {
#ifdef _WIN32
  Sleep((DWORD)milliseconds);
#else
  struct timeval tv;
  tv.tv_sec = (long)(milliseconds / 1000u);
  tv.tv_usec = (long)((milliseconds % 1000u) * 1000u);
  (void)select(0, NULL, NULL, NULL, &tv);
#endif
}

PLATFORM_DEF int* platform__initialized_flag(void) {
  static int initialized = 0;
  return &initialized;
}

#ifdef _WIN32

PLATFORM_DEF HANDLE* platform__input_handle_ptr(void) {
  static HANDLE handle = INVALID_HANDLE_VALUE;
  return &handle;
}

PLATFORM_DEF DWORD* platform__saved_console_mode_ptr(void) {
  static DWORD mode = 0;
  return &mode;
}

PLATFORM_DEF int* platform__has_saved_console_mode_ptr(void) {
  static int has_saved = 0;
  return &has_saved;
}

PLATFORM_DEF void platform__restore_console_mode(void) {
  HANDLE handle = *platform__input_handle_ptr();
  if (*platform__has_saved_console_mode_ptr() && handle != INVALID_HANDLE_VALUE) {
    (void)SetConsoleMode(handle, *platform__saved_console_mode_ptr());
  }
}

PLATFORM_DEF int platform_init(void) {
  DWORD mode;
  HANDLE input_handle;

  platform__last_error_buffer()[0] = '\0';

  if (*platform__initialized_flag()) {
    return 1;
  }

  input_handle = GetStdHandle(STD_INPUT_HANDLE);
  if (input_handle == INVALID_HANDLE_VALUE || input_handle == NULL) {
    platform__set_error("GetStdHandle(STD_INPUT_HANDLE) failed.");
    return 0;
  }
  *platform__input_handle_ptr() = input_handle;

  if (!GetConsoleMode(input_handle, &mode)) {
    platform__set_error("GetConsoleMode failed.");
    return 0;
  }

  *platform__saved_console_mode_ptr() = mode;
  *platform__has_saved_console_mode_ptr() = 1;

  mode &= (DWORD)~(ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT);
  if (!SetConsoleMode(input_handle, mode)) {
    platform__set_error("SetConsoleMode failed.");
    platform__restore_console_mode();
    *platform__has_saved_console_mode_ptr() = 0;
    return 0;
  }

  *platform__initialized_flag() = 1;
  return 1;
}

PLATFORM_DEF void platform_shutdown(void) {
  platform__restore_console_mode();
  *platform__has_saved_console_mode_ptr() = 0;
  *platform__initialized_flag() = 0;
}

PLATFORM_DEF int platform_poll_exit_requested(void) {
  int ch;

  if (!*platform__initialized_flag()) {
    return 0;
  }

  while (_kbhit()) {
    ch = _getch();
    if (ch == 0 || ch == 0xE0) {
      if (_kbhit()) {
        (void)_getch();
      }
      continue;
    }
    if (ch == 0x1B) {
      return 1;
    }
  }

  return 0;
}

#else

PLATFORM_DEF int* platform__stdin_fd_ptr(void) {
  static int fd = -1;
  return &fd;
}

PLATFORM_DEF int* platform__has_saved_termios_ptr(void) {
  static int has_saved = 0;
  return &has_saved;
}

PLATFORM_DEF struct termios* platform__saved_termios_ptr(void) {
  static struct termios saved;
  return &saved;
}

PLATFORM_DEF void platform__restore_terminal(void) {
  int fd = *platform__stdin_fd_ptr();
  if (*platform__has_saved_termios_ptr() && fd >= 0) {
    (void)tcsetattr(fd, TCSANOW, platform__saved_termios_ptr());
  }
}

PLATFORM_DEF int platform__try_read_byte(unsigned char* ch_out) {
  fd_set rfds;
  struct timeval tv;
  ssize_t n;
  int fd = *platform__stdin_fd_ptr();

  FD_ZERO(&rfds);
  FD_SET(fd, &rfds);
  tv.tv_sec = 0;
  tv.tv_usec = 0;

  if (select(fd + 1, &rfds, NULL, NULL, &tv) <= 0) {
    return 0;
  }

  n = read(fd, ch_out, 1);
  if (n <= 0) {
    return 0;
  }

  return 1;
}

PLATFORM_DEF int platform_init(void) {
  struct termios raw;
  int stdin_fd;

  platform__last_error_buffer()[0] = '\0';

  if (*platform__initialized_flag()) {
    return 1;
  }

  stdin_fd = STDIN_FILENO;
  *platform__stdin_fd_ptr() = stdin_fd;

  if (!isatty(stdin_fd)) {
    platform__set_error("stdin is not a TTY.");
    return 0;
  }

  if (tcgetattr(stdin_fd, platform__saved_termios_ptr()) != 0) {
    platform__set_error("tcgetattr failed: %s.", strerror(errno));
    return 0;
  }

  *platform__has_saved_termios_ptr() = 1;
  raw = *platform__saved_termios_ptr();
  raw.c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  raw.c_oflag &= (tcflag_t)~OPOST;
  raw.c_lflag &= (tcflag_t)~(ECHO | ECHONL | ICANON | IEXTEN | ISIG);
  raw.c_cflag &= (tcflag_t)~(CSIZE | PARENB);
  raw.c_cflag |= CS8;
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;

  if (tcsetattr(stdin_fd, TCSANOW, &raw) != 0) {
    platform__set_error("tcsetattr failed: %s.", strerror(errno));
    platform__restore_terminal();
    *platform__has_saved_termios_ptr() = 0;
    return 0;
  }

  *platform__initialized_flag() = 1;
  return 1;
}

PLATFORM_DEF void platform_shutdown(void) {
  platform__restore_terminal();
  *platform__has_saved_termios_ptr() = 0;
  *platform__initialized_flag() = 0;
}

PLATFORM_DEF int platform_poll_exit_requested(void) {
  unsigned char ch;
  int fd = *platform__stdin_fd_ptr();

  if (!*platform__initialized_flag() || fd < 0) {
    return 0;
  }

  while (platform__try_read_byte(&ch)) {
    if (ch != 0x1B) {
      continue;
    }

    if (platform__try_read_byte(&ch) && (ch == '[' || ch == 'O')) {
      while (platform__try_read_byte(&ch)) {
      }
      continue;
    }

    return 1;
  }

  return 0;
}

#endif

#endif
