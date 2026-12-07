/*
 * hcxnmealog.c pulled in as a library for the fuzz targets and the selftest.
 * See hfz_common.h for the approach. main() is renamed so the harness can provide its own entry.
 */
#ifndef HFZ_HCXNMEALOG_H
#define HFZ_HCXNMEALOG_H
#include "hfz_common.h"
#define main hcxnmealog_main
#include "../../hcxnmealog.c"
#undef main

static int hfz_ready;

/* One-time process setup. This is global_init() without its signal handler and timerfd (they only
 * drive the epoll loop, which the harness replaces): packetptr and the AP list. fd_gps and
 * fd_socket_rx are memfds each record is loaded into before process_nmea0183()/process_packet()
 * read() it, like gps_loop() does on the GPS device / gpsd socket and the monitor socket.
 * fh_nmea / fh_tsv are the tool's output tracks (write-only sinks). */
static void hfz_setup(FILE *nmea, FILE *tsv)
{
size_t i;
if(hfz_ready) return;
packetptr = rxbuffer;
if((aplist = (aplist_t*)calloc(APLIST_MAX, APLIST_SIZE)) == NULL) abort();
for(i = 0; i < APLIST_MAX; i++)
	{
	if(((aplist + i)->apdata = (apdata_t*)calloc(1, APDATA_SIZE)) == NULL) abort();
	}
if((fd_gps = memfd_create("hfz_gps", 0)) < 0) abort();
if((fd_socket_rx = memfd_create("hfz_rx", 0)) < 0) abort();
fh_nmea = nmea;
fh_tsv = tsv;
hfz_ready = 1;
}

/* Per-input reset: the AP list, the GPS fix state and the counters go back to their start values. */
static void hfz_reset(void)
{
size_t i;
for(i = 0; i < APLIST_MAX; i++)
	{
	apdata_t *ap = (aplist + i)->apdata;
	memset(aplist + i, 0, APLIST_SIZE);
	memset(ap, 0, APDATA_SIZE);
	(aplist + i)->apdata = ap;
	}
hfz_clock_reset();
fix = 0;
nmeapacketcount = 0;
packetcount = 0;
latitude = longitude = altitude = lat = lon = speed = pdop = hdop = vdop = 0;
ns = ew = altitudeunit = 0;
packetlen = 0;
nmealen = 0;
errorcount = 0;
frequency = 0;
rssi = 0;
memset(&tspecnmea, 0, sizeof(tspecnmea));
memset(&tspecakt, 0, sizeof(tspecakt));
memset(nmearxbuffer, 0, sizeof(nmearxbuffer));
memset(rxbuffer, 0, sizeof(rxbuffer));
}

/* Feed one chunk of the GPS stream: gps_loop() calls process_nmea0183() once per readable event,
 * each call read()ing up to NMEA_SIZE bytes; keep calling until the chunk is drained. */
static void hfz_nmea_chunk(const uint8_t *buf, size_t len)
{
hfz_load_fd(fd_gps, buf, len);
do
	{
	process_nmea0183();
	}
while(nmealen >= NMEA_MIN);
}

static void hfz_frame(const uint8_t *buf, size_t len)
{
hfz_load_fd(fd_socket_rx, buf, len);
process_packet();
}
#endif
