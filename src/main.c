#include "joyportukun.h"

#include <stdio.h>
#include <string.h>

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

static void print_usage(const char* argv0) {
  fprintf(stderr,
          "Usage: %s <serial-port>\n"
          "Examples:\n"
          "  Windows: %s COM5\n"
          "  macOS  : %s /dev/cu.usbmodemXXXX\n"
          "  Ubuntu : %s /dev/ttyACM0\n",
          argv0, argv0, argv0, argv0);
}

int main(int argc, char** argv) {
  JpuDevice dev;
  JpuSnapshot snapshot;
  JpuSnapshot previous;
  uint8_t version[7];

  if (argc < 2) {
    print_usage(argv[0]);
    return 1;
  }

  jpu_init_device(&dev);
  memset(&previous, 0xFF, sizeof(previous));

  if (!jpu_open(&dev, argv[1])) {
    fprintf(stderr, "Open failed: %s\n", jpu_last_error());
    return 1;
  }

  if (!jpu_get_version(&dev, version)) {
    fprintf(stderr, "Version query failed: %s\n", jpu_last_error());
    jpu_close(&dev);
    return 1;
  }

  print_version(version);
  printf("Command mode: %s\n", dev.command_old_mode ? "old" : "new");

  if (!jpu_enter_command_mode(&dev)) {
    fprintf(stderr, "Could not enter command mode: %s\n", jpu_last_error());
    jpu_close(&dev);
    return 1;
  }

  if (!jpu_initialize_for_input(&dev)) {
    fprintf(stderr, "Input initialization failed: %s\n", jpu_last_error());
    jpu_close(&dev);
    return 1;
  }

  printf("Polling started. Press Ctrl+C to stop.\n\n");

  for (;;) {
    if (!jpu_read_snapshot(&dev, &snapshot)) {
      fprintf(stderr, "Read failed: %s\n", jpu_last_error());
      break;
    }

    if (memcmp(&snapshot, &previous, sizeof(snapshot)) != 0) {
      print_buttons("Port A", snapshot.port_a, &snapshot.joy1);
      print_buttons("Port B", snapshot.port_b, &snapshot.joy2);
      printf("Port C raw=0x%02X\n\n", snapshot.port_c);
      previous = snapshot;
    }

    jpu_sleep_ms(50);
  }

  jpu_close(&dev);
  return 0;
}
