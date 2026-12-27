#include <errno.h>
#include <fcntl.h>
#include <linux/hidraw.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int is_zero_payload(const uint8_t *buf, uint32_t len) {
    for (uint32_t i = 1; i < len; i++) {
        if (buf[i] != 0) {
            return 0;
        }
    }
    return 1;
}

/*
 * Query a 64-byte unnumbered HID feature report on Linux hidraw.
 *
 * `req_buf` must be 65 bytes: req_buf[0] = 0x00 (report ID),
 * req_buf[1..64] = 64-byte vendor payload.
 * `out_buf` must be at least 65 bytes: out_buf[0] = 0x00,
 * out_buf[1..64] = 64-byte response payload.
 *
 * Returns 0 on success, or -errno on failure (e.g., -EACCES, -ENOENT, -EIO).
 */
int32_t r5_query_feature_report(
    const char *dev_path,
    const uint8_t *req_buf,
    uint32_t req_len,
    uint8_t *out_buf,
    uint32_t out_len
) {
    if (!dev_path || !req_buf || !out_buf || req_len < 65 || out_len < 65) {
        return -EINVAL;
    }

    int fd = open(dev_path, O_RDWR | O_NONBLOCK);
    if (fd < 0) {
        return -errno;
    }

    uint8_t tx[65];
    memcpy(tx, req_buf, 65);

    if (ioctl(fd, HIDIOCSFEATURE(65), tx) < 0) {
        int err = errno;
        close(fd);
        return -err;
    }

    usleep(15000);

    uint8_t rx[65];
    memset(rx, 0, sizeof(rx));
    rx[0] = tx[0];

    if (ioctl(fd, HIDIOCGFEATURE(65), rx) < 0) {
        int err = errno;
        close(fd);
        return -err;
    }

    // If the mouse/dongle just woke up, give it one extra 25ms window to populate the report.
    if (is_zero_payload(rx, 65) || rx[8] == 0) {
        usleep(25000);
        memset(rx, 0, sizeof(rx));
        rx[0] = tx[0];
        if (ioctl(fd, HIDIOCGFEATURE(65), rx) < 0) {
            int err = errno;
            close(fd);
            return -err;
        }
    }

    close(fd);
    memcpy(out_buf, rx, 65);
    return 0;
}
