#include "platform.h"

#include <stdarg.h>
#include <stdio.h>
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

static char g_platform_last_error[512];
static int g_platform_initialized = 0;

#ifdef _WIN32
static HANDLE g_input_handle = INVALID_HANDLE_VALUE;
static DWORD g_saved_console_mode = 0;
static int g_has_saved_console_mode = 0;
#else
static int g_stdin_fd = -1;
static int g_has_saved_termios = 0;
static struct termios g_saved_termios;
#endif

static void platform_set_error(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(g_platform_last_error, sizeof(g_platform_last_error), fmt, args);
  va_end(args);
}

const char* platform_last_error(void) {
  return g_platform_last_error;
}

void platform_sleep_ms(unsigned milliseconds) {
#ifdef _WIN32
  Sleep((DWORD)milliseconds);
#else
  struct timeval tv;
  tv.tv_sec = (long)(milliseconds / 1000u);
  tv.tv_usec = (long)((milliseconds % 1000u) * 1000u);
  (void)select(0, NULL, NULL, NULL, &tv);
#endif
}

#ifdef _WIN32

static void platform_restore_console_mode(void) {
  if (g_has_saved_console_mode && g_input_handle != INVALID_HANDLE_VALUE) {
    (void)SetConsoleMode(g_input_handle, g_saved_console_mode);
  }
}

int platform_init(void) {
  DWORD mode;

  g_platform_last_error[0] = '\0';

  if (g_platform_initialized) {
    return 1;
  }

  g_input_handle = GetStdHandle(STD_INPUT_HANDLE);
  if (g_input_handle == INVALID_HANDLE_VALUE || g_input_handle == NULL) {
    platform_set_error("GetStdHandle(STD_INPUT_HANDLE) failed.");
    return 0;
  }

  if (!GetConsoleMode(g_input_handle, &mode)) {
    platform_set_error("GetConsoleMode failed.");
    return 0;
  }

  g_saved_console_mode = mode;
  g_has_saved_console_mode = 1;

  mode &= (DWORD)~(ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT);
  if (!SetConsoleMode(g_input_handle, mode)) {
    platform_set_error("SetConsoleMode failed.");
    platform_restore_console_mode();
    g_has_saved_console_mode = 0;
    return 0;
  }

  g_platform_initialized = 1;
  return 1;
}

void platform_shutdown(void) {
  platform_restore_console_mode();
  g_has_saved_console_mode = 0;
  g_platform_initialized = 0;
}

int platform_poll_exit_requested(void) {
  int ch;

  if (!g_platform_initialized) {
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

static void platform_restore_terminal(void) {
  if (g_has_saved_termios && g_stdin_fd >= 0) {
    (void)tcsetattr(g_stdin_fd, TCSANOW, &g_saved_termios);
  }
}

static int platform_try_read_byte(unsigned char* ch_out) {
  fd_set rfds;
  struct timeval tv;
  ssize_t n;

  FD_ZERO(&rfds);
  FD_SET(g_stdin_fd, &rfds);
  tv.tv_sec = 0;
  tv.tv_usec = 0;

  if (select(g_stdin_fd + 1, &rfds, NULL, NULL, &tv) <= 0) {
    return 0;
  }

  n = read(g_stdin_fd, ch_out, 1);
  if (n <= 0) {
    return 0;
  }

  return 1;
}

int platform_init(void) {
  struct termios raw;

  g_platform_last_error[0] = '\0';

  if (g_platform_initialized) {
    return 1;
  }

  g_stdin_fd = STDIN_FILENO;
  if (!isatty(g_stdin_fd)) {
    platform_set_error("stdin is not a TTY.");
    return 0;
  }

  if (tcgetattr(g_stdin_fd, &g_saved_termios) != 0) {
    platform_set_error("tcgetattr failed: %s.", strerror(errno));
    return 0;
  }

  g_has_saved_termios = 1;
  raw = g_saved_termios;
  raw.c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  raw.c_oflag &= (tcflag_t)~OPOST;
  raw.c_lflag &= (tcflag_t)~(ECHO | ECHONL | ICANON | IEXTEN | ISIG);
  raw.c_cflag &= (tcflag_t)~(CSIZE | PARENB);
  raw.c_cflag |= CS8;
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 0;

  if (tcsetattr(g_stdin_fd, TCSANOW, &raw) != 0) {
    platform_set_error("tcsetattr failed: %s.", strerror(errno));
    platform_restore_terminal();
    g_has_saved_termios = 0;
    return 0;
  }

  g_platform_initialized = 1;
  return 1;
}

void platform_shutdown(void) {
  platform_restore_terminal();
  g_has_saved_termios = 0;
  g_platform_initialized = 0;
}

int platform_poll_exit_requested(void) {
  unsigned char ch;

  if (!g_platform_initialized || g_stdin_fd < 0) {
    return 0;
  }

  while (platform_try_read_byte(&ch)) {
    if (ch != 0x1B) {
      continue;
    }

    if (platform_try_read_byte(&ch) && (ch == '[' || ch == 'O')) {
      while (platform_try_read_byte(&ch)) {
      }
      continue;
    }

    return 1;
  }

  return 0;
}

#endif
