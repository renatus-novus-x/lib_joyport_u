#include "joyportukun.h"
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static JpuDevice g_dev;
static int g_dev_initialized = 0;

static void print_version(const uint8_t version[7]) {
  int i;
  printf("Version bytes:");
  for (i = 0; i < 7; ++i) {
    printf(" %02X", version[i]);
  }
  printf("\nVersion text : ");
  for (i = 0; i < 7; ++i) {
    uint8_t c = version[i];
    if (c >= 0x20u && c <= 0x7Eu) {
      putchar((int)c);
    } else {
      putchar('.');
    }
  }
  printf("\n");
}

static void print_buttons(const char* name, uint8_t raw, const JpuButtons* b) {
  printf(
    "%s raw=0x%02X  U=%d D=%d L=%d R=%d A=%d B=%d\n",
    name,
    raw,
    b->up,
    b->down,
    b->left,
    b->right,
    b->button_a,
    b->button_b
  );
}

static const char* app_name_from_path(const char* path) {
  const char* name;
  const char* p;

  name = path;
  for (p = path; *p != '\0'; ++p) {
    if (*p == '/' || *p == '\\') {
      name = p + 1;
    }
  }
  return *name != '\0' ? name : path;
}

static void print_usage(const char* argv0) {
  const char* app_name = app_name_from_path(argv0);
  fprintf(stderr,
          "Usage: %s <serial-port>\n"
          "Example:\n"
          "  %s COM5\n",
          app_name,
          app_name);
}

static void app_cleanup(void) {
  platform_shutdown();

  if (g_dev_initialized && g_dev.is_open) {
    printf("Finalizing JoyPortUkun...\n");
    jpu_close(&g_dev);
    printf("JoyPortUkun has been closed cleanly.\n");
  }
}

int main(int argc, char** argv) {
  JpuSnapshot snapshot;
  JpuSnapshot previous;
  uint8_t version[7];

  if (argc < 2) {
    print_usage(argv[0]);
    return 1;
  }

  jpu_init_device(&g_dev);
  g_dev_initialized = 1;
  memset(&previous, 0xFF, sizeof(previous));

  atexit(app_cleanup);

  printf("Initializing JoyPortUkun on %s...\n", argv[1]);

  if (!jpu_open(&g_dev, argv[1])) {
    fprintf(stderr, "Initialization failed: %s\n", jpu_last_error());
    return 1;
  }

  printf("JoyPortUkun connection established.\n");
  printf("Running the version handshake...\n");

  if (!jpu_get_version(&g_dev, version)) {
    fprintf(stderr, "Version query failed: %s\n", jpu_last_error());
    return 1;
  }

  print_version(version);
  printf("Command mode: %s\n", g_dev.command_old_mode ? "old" : "new");

  if (!jpu_enter_command_mode(&g_dev)) {
    fprintf(stderr, "Failed to enter command mode: %s\n", jpu_last_error());
    return 1;
  }

  printf("Command mode is ready.\n");
  printf("Configuring JoyPortUkun for joystick input...\n");

  if (!jpu_initialize_for_input(&g_dev)) {
    fprintf(stderr, "Joystick input setup failed: %s\n", jpu_last_error());
    return 1;
  }

  if (!platform_init()) {
    fprintf(stderr, "Platform initialization failed: %s\n", platform_last_error());
    return 1;
  }

  printf("JoyPortUkun is ready. Polling has started. Press ESC to stop cleanly.\n\n");

  for (;;) {
    if (platform_poll_exit_requested()) {
      printf("ESC detected. Stopping...\n");
      break;
    }
    if (!jpu_read_snapshot(&g_dev, &snapshot)) {
      fprintf(stderr, "Read failed: %s\n", jpu_last_error());
      break;
    }

    if (memcmp(&snapshot, &previous, sizeof(snapshot)) != 0) {
      print_buttons("Port A", snapshot.port_a, &snapshot.joy1);
      print_buttons("Port B", snapshot.port_b, &snapshot.joy2);
      printf("Port C raw=0x%02X\n\n", snapshot.port_c);
      previous = snapshot;
    }

    platform_sleep_ms(50);
  }

  return 0;
}
