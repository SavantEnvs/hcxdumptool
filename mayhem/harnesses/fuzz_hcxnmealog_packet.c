/*
 * Fuzz target: hcxnmealog's 802.11 path, process_packet().
 *
 * gps_loop() calls process_packet() when the monitor socket (fd_socket_rx) is readable: it read()s
 * one radiotap+802.11 frame and, for beacons and probe responses, walks the radiotap fields
 * (get_radiotapfield), parses the IEs incl. RSN/WPA AKM and cipher suites (get_tags) into the AP
 * list and writes the NMEA waypoint + TSV lines. That handler only runs while a GPS fix of the same
 * second is present, so the GPS stream is part of the input.
 *
 * Input: records of [u16le length][bytes] (hfz_common.h). The first record is a chunk of the GPS
 * stream (NMEA 0183, fed to process_nmea0183()), every following record is a radiotap header +
 * 802.11 frame. Everything is reset before the next input.
 */
#include "hfz_hcxnmealog.h"

static int hfz_index;

static void hfz_record(const uint8_t *buf, size_t len)
{
if(hfz_index++ == 0) hfz_nmea_chunk(buf, len);
else hfz_frame(buf, len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
static FILE *sink;
if(sink == NULL && (sink = fopen("/dev/null", "w")) == NULL) abort();
hfz_setup(sink, sink);
hfz_reset();
hfz_index = 0;
hfz_for_each_record(data, size, hfz_record);
return 0;
}
