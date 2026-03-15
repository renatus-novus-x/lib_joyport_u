#ifndef JOYPORTUKUN_H
#define JOYPORTUKUN_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#else
  #include <errno.h>
  #include <fcntl.h>
  #include <unistd.h>
  #include <termios.h>
  #include <sys/types.h>
  #include <sys/stat.h>
  #include <sys/time.h>
  #include <sys/select.h>
  #ifdef __APPLE__
    #include <sys/ioctl.h>
    #include <IOKit/serial/ioss.h>
  #endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef JPU_DEF
#define JPU_DEF static inline
#endif

#define JPU_MODE_NOTIFY       0x31u
#define JPU_MODE_COMMAND      0x37u
#define JPU_MODE_COMMAND_OLD  0x32u

#define JPU_CMD_READ_PORT_A   0x3Au
#define JPU_CMD_READ_PORT_B   0x3Bu
#define JPU_CMD_READ_PORT_C   0x3Cu

typedef struct JpuButtons {
  int up;
  int down;
  int left;
  int right;
  int button_a;
  int button_b;
} JpuButtons;

typedef struct JpuSnapshot {
  uint8_t port_a;
  uint8_t port_b;
  uint8_t port_c;
  JpuButtons joy1;
  JpuButtons joy2;
} JpuSnapshot;

typedef struct JpuDevice {
#ifdef _WIN32
  HANDLE handle;
#else
  int fd;
#endif
  int is_open;
  int command_old_mode;
  uint8_t control_word;
  uint8_t latched_port_a;
  uint8_t latched_port_b;
  uint8_t latched_port_c_lower;
  uint8_t latched_port_c_upper;
  uint8_t port_a_cache[255];
  size_t port_a_cache_len;
  size_t port_a_cache_pos;
  char port_name[128];
} JpuDevice;

JPU_DEF void jpu_init_device(JpuDevice* dev);
JPU_DEF int jpu_open(JpuDevice* dev, const char* port_name);
JPU_DEF void jpu_close(JpuDevice* dev);

JPU_DEF int jpu_get_version(JpuDevice* dev, uint8_t version_out[7]);
JPU_DEF int jpu_enter_command_mode(JpuDevice* dev);
JPU_DEF int jpu_set_control_word(JpuDevice* dev, uint8_t ppi_control_word);
JPU_DEF int jpu_initialize_for_input(JpuDevice* dev);

JPU_DEF int jpu_read_port_a(JpuDevice* dev, uint8_t* value_out);
JPU_DEF int jpu_read_port_b(JpuDevice* dev, uint8_t* value_out);
JPU_DEF int jpu_read_port_c(JpuDevice* dev, uint8_t* value_out);
JPU_DEF int jpu_read_snapshot(JpuDevice* dev, JpuSnapshot* snapshot_out);

JPU_DEF int jpu_write_port_a(JpuDevice* dev, uint8_t value);
JPU_DEF int jpu_write_port_b(JpuDevice* dev, uint8_t value);
JPU_DEF int jpu_write_port_c_upper(JpuDevice* dev, uint8_t upper_nibble);
JPU_DEF int jpu_write_control_bit(JpuDevice* dev, unsigned bit_index, unsigned bit_value);

JPU_DEF void jpu_decode_standard_2button(uint8_t raw_value, JpuButtons* buttons_out);
JPU_DEF void jpu_sleep_ms(unsigned milliseconds);
JPU_DEF const char* jpu_last_error(void);

#ifdef __cplusplus
}
#endif

/*
 * Header-only implementation
 */

JPU_DEF char* jpu__last_error_buffer(void) {
  static char buffer[512];
  return buffer;
}

JPU_DEF void jpu__set_error(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  vsnprintf(jpu__last_error_buffer(), 512u, fmt, args);
  va_end(args);
}

JPU_DEF const char* jpu_last_error(void) {
  return jpu__last_error_buffer();
}

JPU_DEF void jpu_sleep_ms(unsigned milliseconds) {
#ifdef _WIN32
  Sleep((DWORD)milliseconds);
#else
  struct timeval tv;
  tv.tv_sec = (long)(milliseconds / 1000u);
  tv.tv_usec = (long)((milliseconds % 1000u) * 1000u);
  (void)select(0, NULL, NULL, NULL, &tv);
#endif
}

#ifndef _WIN32
JPU_DEF void jpu__make_raw(struct termios* tio) {
  tio->c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  tio->c_oflag &= (tcflag_t)~OPOST;
  tio->c_lflag &= (tcflag_t)~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
  tio->c_cflag &= (tcflag_t)~(CSIZE | PARENB);
  tio->c_cflag |= CS8;
}
#endif

JPU_DEF void jpu__clear_port_a_cache(JpuDevice* dev) {
  dev->port_a_cache_len = 0u;
  dev->port_a_cache_pos = 0u;
}

JPU_DEF void jpu_init_device(JpuDevice* dev) {
  memset(dev, 0, sizeof(*dev));
#ifdef _WIN32
  dev->handle = INVALID_HANDLE_VALUE;
#else
  dev->fd = -1;
#endif
  dev->latched_port_a = 0xFFu;
  dev->latched_port_b = 0xFFu;
  dev->latched_port_c_lower = 0x00u;
  dev->latched_port_c_upper = 0x00u;
  dev->control_word = 0x00u;
}

JPU_DEF int jpu__port_a_is_input(const JpuDevice* dev) {
  return (dev->control_word & 0x10u) != 0u;
}

JPU_DEF int jpu__port_b_is_input(const JpuDevice* dev) {
  return (dev->control_word & 0x02u) != 0u;
}

JPU_DEF int jpu__port_c_upper_is_input(const JpuDevice* dev) {
  return (dev->control_word & 0x08u) != 0u;
}

JPU_DEF int jpu__write_all(JpuDevice* dev, const void* data, size_t size) {
  const uint8_t* p;
  size_t total;

  if (!dev || !dev->is_open) {
    jpu__set_error("The device is not open.");
    return 0;
  }

  p = (const uint8_t*)data;
  total = 0u;
  while (total < size) {
#ifdef _WIN32
    DWORD written = 0;
    if (!WriteFile(dev->handle, p + total, (DWORD)(size - total), &written, NULL)) {
      jpu__set_error("WriteFile failed.");
      return 0;
    }
    if (written == 0u) {
      jpu__set_error("WriteFile returned zero bytes.");
      return 0;
    }
    total += (size_t)written;
#else
    ssize_t written = write(dev->fd, p + total, size - total);
    if (written < 0) {
      jpu__set_error("write failed: %s.", strerror(errno));
      return 0;
    }
    if (written == 0) {
      jpu__set_error("write returned zero bytes.");
      return 0;
    }
    total += (size_t)written;
#endif
  }
  return 1;
}

JPU_DEF int jpu__read_exact(JpuDevice* dev, void* data, size_t size) {
  uint8_t* p;
  size_t total;

  if (!dev || !dev->is_open) {
    jpu__set_error("The device is not open.");
    return 0;
  }

  p = (uint8_t*)data;
  total = 0u;
  while (total < size) {
#ifdef _WIN32
    DWORD count = 0;
    if (!ReadFile(dev->handle, p + total, (DWORD)(size - total), &count, NULL)) {
      jpu__set_error("ReadFile failed.");
      return 0;
    }
    if (count == 0u) {
      jpu__set_error("Timed out while reading %zu byte(s).", size - total);
      return 0;
    }
    total += (size_t)count;
#else
    ssize_t count = read(dev->fd, p + total, size - total);
    if (count < 0) {
      jpu__set_error("read failed: %s.", strerror(errno));
      return 0;
    }
    if (count == 0) {
      jpu__set_error("Timed out while reading %zu byte(s).", size - total);
      return 0;
    }
    total += (size_t)count;
#endif
  }
  return 1;
}

JPU_DEF int jpu__write_u8(JpuDevice* dev, uint8_t value) {
  return jpu__write_all(dev, &value, 1u);
}

JPU_DEF int jpu__read_u8(JpuDevice* dev, uint8_t* value_out) {
  return jpu__read_exact(dev, value_out, 1u);
}

JPU_DEF int jpu_open(JpuDevice* dev, const char* port_name) {
  if (!dev || !port_name || !*port_name) {
    jpu__set_error("A valid serial port name is required.");
    return 0;
  }

#ifdef _WIN32
  {
    char full_name[160];
    DCB dcb;
    COMMTIMEOUTS timeouts;

    if (strncmp(port_name, "\\\\.\\", 4) == 0) {
      snprintf(full_name, sizeof(full_name), "%s", port_name);
    } else {
      snprintf(full_name, sizeof(full_name), "\\\\.\\%s", port_name);
    }

    dev->handle = CreateFileA(
      full_name,
      GENERIC_READ | GENERIC_WRITE,
      0,
      NULL,
      OPEN_EXISTING,
      0,
      NULL
    );
    if (dev->handle == INVALID_HANDLE_VALUE) {
      jpu__set_error("Could not open %s.", full_name);
      return 0;
    }

    if (!SetupComm(dev->handle, 4096, 4096)) {
      jpu__set_error("SetupComm failed.");
      jpu_close(dev);
      return 0;
    }
    PurgeComm(dev->handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);

    memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(dev->handle, &dcb)) {
      jpu__set_error("GetCommState failed.");
      jpu_close(dev);
      return 0;
    }

    dcb.BaudRate = 480000000u;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;

    if (!SetCommState(dev->handle, &dcb)) {
      dcb.BaudRate = CBR_115200;
      if (!SetCommState(dev->handle, &dcb)) {
        jpu__set_error("SetCommState failed for both 480000000 and 115200 baud.");
        jpu_close(dev);
        return 0;
      }
    }

    memset(&timeouts, 0, sizeof(timeouts));
    timeouts.ReadIntervalTimeout = 0;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 500;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 500;
    if (!SetCommTimeouts(dev->handle, &timeouts)) {
      jpu__set_error("SetCommTimeouts failed.");
      jpu_close(dev);
      return 0;
    }

    EscapeCommFunction(dev->handle, CLRRTS);
    EscapeCommFunction(dev->handle, CLRDTR);
    jpu_sleep_ms(20u);

    PurgeComm(dev->handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);

    EscapeCommFunction(dev->handle, SETRTS);
    EscapeCommFunction(dev->handle, SETDTR);
    jpu_sleep_ms(50u);

    PurgeComm(dev->handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);
  }
#else
  {
    struct termios tio;

    dev->fd = open(port_name, O_RDWR | O_NOCTTY);
    if (dev->fd < 0) {
      jpu__set_error("Could not open %s: %s.", port_name, strerror(errno));
      return 0;
    }

    if (tcflush(dev->fd, TCIOFLUSH) != 0) {
      jpu__set_error("tcflush failed: %s.", strerror(errno));
      jpu_close(dev);
      return 0;
    }

    memset(&tio, 0, sizeof(tio));
    if (tcgetattr(dev->fd, &tio) != 0) {
      jpu__set_error("tcgetattr failed: %s.", strerror(errno));
      jpu_close(dev);
      return 0;
    }

    jpu__make_raw(&tio);
    tio.c_cflag |= (CLOCAL | CREAD);
    tio.c_cflag &= (tcflag_t)~PARENB;
    tio.c_cflag &= (tcflag_t)~CSTOPB;
    tio.c_cflag &= (tcflag_t)~CSIZE;
    tio.c_cflag |= CS8;
#ifdef CRTSCTS
    tio.c_cflag &= (tcflag_t)~CRTSCTS;
#endif

    cfsetispeed(&tio, B115200);
    cfsetospeed(&tio, B115200);
    tio.c_cc[VMIN] = 0;
    tio.c_cc[VTIME] = 5;

    if (tcsetattr(dev->fd, TCSANOW, &tio) != 0) {
      jpu__set_error("tcsetattr failed: %s.", strerror(errno));
      jpu_close(dev);
      return 0;
    }

#ifdef __APPLE__
    {
      speed_t requested_speed = (speed_t)480000000u;
      if (ioctl(dev->fd, IOSSIOSPEED, &requested_speed) != 0) {
        /* Keep the portable 115200 configuration as a fallback. */
      }
    }
#endif
  }
#endif

  dev->is_open = 1;
  snprintf(dev->port_name, sizeof(dev->port_name), "%s", port_name);
  jpu__clear_port_a_cache(dev);
  jpu_sleep_ms(50u);
  return 1;
}

JPU_DEF void jpu_close(JpuDevice* dev) {
  if (!dev) {
    return;
  }

#ifdef _WIN32
  if (dev->handle != INVALID_HANDLE_VALUE) {
    EscapeCommFunction(dev->handle, CLRRTS);
    EscapeCommFunction(dev->handle, CLRDTR);
    jpu_sleep_ms(20u);
    PurgeComm(dev->handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);
    CloseHandle(dev->handle);
  }
  dev->handle = INVALID_HANDLE_VALUE;
#else
  if (dev->fd >= 0) {
    tcflush(dev->fd, TCIOFLUSH);
    close(dev->fd);
  }
  dev->fd = -1;
#endif

  dev->is_open = 0;
  dev->command_old_mode = 0;
  jpu__clear_port_a_cache(dev);
}

JPU_DEF int jpu_get_version(JpuDevice* dev, uint8_t version_out[7]) {
  uint8_t cmd;

  if (!version_out) {
    jpu__set_error("version_out must not be NULL.");
    return 0;
  }

  cmd = (uint8_t)'v';
  if (!jpu__write_u8(dev, cmd)) {
    return 0;
  }
  if (!jpu__read_exact(dev, version_out, 7u)) {
    return 0;
  }

  dev->command_old_mode = (version_out[1] < (uint8_t)'2');
  return 1;
}

JPU_DEF int jpu_enter_command_mode(JpuDevice* dev) {
  uint8_t mode_cmd;
  uint8_t ack;

  mode_cmd = dev->command_old_mode ? (uint8_t)JPU_MODE_COMMAND_OLD : (uint8_t)JPU_MODE_COMMAND;
  if (!jpu__write_u8(dev, mode_cmd)) {
    return 0;
  }
  if (!jpu__read_u8(dev, &ack)) {
    return 0;
  }
  if (ack != (uint8_t)JPU_MODE_COMMAND && ack != (uint8_t)JPU_MODE_COMMAND_OLD) {
    jpu__set_error("Unexpected mode acknowledgement: 0x%02X.", ack);
    return 0;
  }
  return 1;
}

JPU_DEF int jpu_set_control_word(JpuDevice* dev, uint8_t ppi_control_word) {
  uint8_t encoded;

  encoded = (uint8_t)(0x40u | ((ppi_control_word & 0x78u) >> 1) | (ppi_control_word & 0x03u));
  if (!jpu__write_u8(dev, encoded)) {
    return 0;
  }
  dev->control_word = ppi_control_word;
  jpu__clear_port_a_cache(dev);
  return 1;
}

JPU_DEF int jpu_initialize_for_input(JpuDevice* dev) {
  if (!jpu_set_control_word(dev, 0x9Au)) {
    return 0;
  }
  if (!jpu_write_port_c_upper(dev, 0x00u)) {
    return 0;
  }
  return 1;
}

JPU_DEF int jpu_read_port_a(JpuDevice* dev, uint8_t* value_out) {
  uint8_t cmd;
  uint8_t first;
  uint8_t burst_count;

  if (!value_out) {
    jpu__set_error("value_out must not be NULL.");
    return 0;
  }
  if (!jpu__port_a_is_input(dev)) {
    *value_out = dev->latched_port_a;
    return 1;
  }

  if (dev->port_a_cache_pos < dev->port_a_cache_len) {
    *value_out = dev->port_a_cache[dev->port_a_cache_pos++];
    if (dev->port_a_cache_pos >= dev->port_a_cache_len) {
      jpu__clear_port_a_cache(dev);
    }
    return 1;
  }

  cmd = (uint8_t)JPU_CMD_READ_PORT_A;
  if (!jpu__write_u8(dev, cmd)) {
    return 0;
  }
  if (!jpu__read_u8(dev, &first)) {
    return 0;
  }

  if (!dev->command_old_mode && (first & 0x80u) == 0u && first > 0u) {
    burst_count = first;
    if (!jpu__read_exact(dev, dev->port_a_cache, burst_count)) {
      return 0;
    }
    dev->port_a_cache_len = burst_count;
    dev->port_a_cache_pos = 1u;
    *value_out = dev->port_a_cache[0];
    if (dev->port_a_cache_pos >= dev->port_a_cache_len) {
      jpu__clear_port_a_cache(dev);
    }
    return 1;
  }

  *value_out = first;
  return 1;
}

JPU_DEF int jpu_read_port_b(JpuDevice* dev, uint8_t* value_out) {
  uint8_t cmd;

  if (!value_out) {
    jpu__set_error("value_out must not be NULL.");
    return 0;
  }
  if (!jpu__port_b_is_input(dev)) {
    *value_out = dev->latched_port_b;
    return 1;
  }

  cmd = (uint8_t)JPU_CMD_READ_PORT_B;
  if (!jpu__write_u8(dev, cmd)) {
    return 0;
  }
  if (!jpu__read_u8(dev, value_out)) {
    return 0;
  }
  return 1;
}

JPU_DEF int jpu_read_port_c(JpuDevice* dev, uint8_t* value_out) {
  uint8_t cmd;
  uint8_t upper;

  if (!value_out) {
    jpu__set_error("value_out must not be NULL.");
    return 0;
  }

  if (!jpu__port_c_upper_is_input(dev)) {
    *value_out = (uint8_t)(dev->latched_port_c_upper | dev->latched_port_c_lower);
    return 1;
  }

  cmd = (uint8_t)JPU_CMD_READ_PORT_C;
  if (!jpu__write_u8(dev, cmd)) {
    return 0;
  }
  if (!jpu__read_u8(dev, &upper)) {
    return 0;
  }
  upper &= 0xF0u;
  *value_out = (uint8_t)(upper | dev->latched_port_c_lower);
  return 1;
}

JPU_DEF int jpu_read_snapshot(JpuDevice* dev, JpuSnapshot* snapshot_out) {
  if (!snapshot_out) {
    jpu__set_error("snapshot_out must not be NULL.");
    return 0;
  }

  if (!jpu_read_port_a(dev, &snapshot_out->port_a)) {
    return 0;
  }
  if (!jpu_read_port_b(dev, &snapshot_out->port_b)) {
    return 0;
  }
  if (!jpu_read_port_c(dev, &snapshot_out->port_c)) {
    return 0;
  }

  jpu_decode_standard_2button(snapshot_out->port_a, &snapshot_out->joy1);
  jpu_decode_standard_2button(snapshot_out->port_b, &snapshot_out->joy2);
  return 1;
}

JPU_DEF int jpu_write_port_a(JpuDevice* dev, uint8_t value) {
  uint8_t cmd;

  dev->latched_port_a = value;
  cmd = (uint8_t)(0x80u | (value & 0x6Fu));
  return jpu__write_u8(dev, cmd);
}

JPU_DEF int jpu_write_port_b(JpuDevice* dev, uint8_t value) {
  uint8_t cmd;

  dev->latched_port_b = value;
  cmd = (uint8_t)(0x90u | (value & 0x6Fu));
  return jpu__write_u8(dev, cmd);
}

JPU_DEF int jpu_write_port_c_upper(JpuDevice* dev, uint8_t upper_nibble) {
  uint8_t cmd;

  dev->latched_port_c_upper = (uint8_t)((upper_nibble & 0x0Fu) << 4);
  cmd = (uint8_t)(upper_nibble & 0x0Fu);
  jpu__clear_port_a_cache(dev);
  return jpu__write_u8(dev, cmd);
}

JPU_DEF int jpu_write_control_bit(JpuDevice* dev, unsigned bit_index, unsigned bit_value) {
  uint8_t cmd;
  uint8_t ack;

  if (bit_index > 7u) {
    jpu__set_error("bit_index must be in the range 0..7.");
    return 0;
  }

  if (bit_index < 4u) {
    if (bit_value) {
      dev->latched_port_c_lower = (uint8_t)(dev->latched_port_c_lower | (1u << bit_index));
    } else {
      dev->latched_port_c_lower = (uint8_t)(dev->latched_port_c_lower & (uint8_t)~(1u << bit_index));
    }
  } else {
    unsigned shift = bit_index - 4u;
    if (bit_value) {
      dev->latched_port_c_upper = (uint8_t)(dev->latched_port_c_upper | (1u << (shift + 4u)));
    } else {
      dev->latched_port_c_upper = (uint8_t)(dev->latched_port_c_upper & (uint8_t)~(1u << (shift + 4u)));
    }
  }

  cmd = (uint8_t)(0x10u | (((uint8_t)bit_index << 1) & 0x0Eu) | (bit_value ? 1u : 0u));
  if (!jpu__write_u8(dev, cmd)) {
    return 0;
  }

  if (!dev->command_old_mode && bit_index == 4u) {
    if (!jpu__read_u8(dev, &ack)) {
      return 0;
    }
    if (ack == 0xFFu) {
      jpu__clear_port_a_cache(dev);
    }
  }
  return 1;
}

JPU_DEF void jpu_decode_standard_2button(uint8_t raw_value, JpuButtons* buttons_out) {
  if (!buttons_out) {
    return;
  }

  buttons_out->up = ((raw_value & 0x01u) == 0u);
  buttons_out->down = ((raw_value & 0x02u) == 0u);
  buttons_out->left = ((raw_value & 0x04u) == 0u);
  buttons_out->right = ((raw_value & 0x08u) == 0u);
  buttons_out->button_a = ((raw_value & 0x20u) == 0u);
  buttons_out->button_b = ((raw_value & 0x40u) == 0u);
}

#endif
