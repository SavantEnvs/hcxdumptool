/*
 * Shared harness plumbing for the hcxdumptool / hcxnmealog fuzz targets.
 *
 * Both tools are single translation units whose functions and globals are all `static`, and whose
 * real entry (main) needs root, a monitor-mode NIC and netlink. The harnesses therefore #include the
 * tool's .c file (main renamed) and drive its own per-packet read routine through the fd it reads
 * from (fd_socket_rx / fd_gps), pointed at a memfd that holds one fuzz record at a time.
 *
 * Environment mocks (no upstream code is replaced):
 *  - clock_gettime() is redirected to a deterministic clock that is reset per input and advances
 *    1 microsecond per call, so an input's behaviour (timestamps, "same second" checks, the rand()
 *    seed derived from the clock in init_values()) depends only on that input.
 *
 * Include this BEFORE the tool's .c file: the system headers come in first, then the macro.
 */
#ifndef HFZ_COMMON_H
#define HFZ_COMMON_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define HFZ_EPOCH 1700000000

static struct timespec hfz_now = { HFZ_EPOCH, 0 };

static void hfz_clock_reset(void)
{
hfz_now.tv_sec = HFZ_EPOCH;
hfz_now.tv_nsec = 0;
}

static int hfz_clock_gettime(clockid_t clk, struct timespec *ts)
{
(void)clk;
hfz_now.tv_nsec += 1000;
if(hfz_now.tv_nsec >= 1000000000L)
	{
	hfz_now.tv_sec++;
	hfz_now.tv_nsec -= 1000000000L;
	}
*ts = hfz_now;
return 0;
}

#define clock_gettime(c, t) hfz_clock_gettime((c), (t))

/* Replace the whole content of fd with buf[0..len) and rewind it. */
static void hfz_load_fd(int fd, const uint8_t *buf, size_t len)
{
if(ftruncate(fd, 0) != 0) abort();
if(len > 0 && pwrite(fd, buf, len, 0) != (ssize_t)len) abort();
if(lseek(fd, 0, SEEK_SET) != 0) abort();
}

/*
 * Input format shared by the packet targets: a sequence of records, each a little-endian u16 length
 * followed by that many bytes (a radiotap header + 802.11 frame, exactly what the AF_PACKET monitor
 * socket delivers per read()). A final short record takes whatever bytes remain.
 * Calls cb(record, len) for each record.
 */
static void hfz_for_each_record(const uint8_t *data, size_t size, void (*cb)(const uint8_t *, size_t))
{
size_t off = 0;
while(off + 2 <= size)
	{
	size_t l = (size_t)data[off] | ((size_t)data[off + 1] << 8);
	off += 2;
	if(l > size - off) l = size - off;
	cb(data + off, l);
	off += l;
	}
}

#endif
