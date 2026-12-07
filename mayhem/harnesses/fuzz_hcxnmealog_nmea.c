/*
 * Fuzz target: hcxnmealog's NMEA 0183 reader, process_nmea0183().
 *
 * gps_loop() calls process_nmea0183() when the GPS serial device or gpsd TCP socket (fd_gps) is
 * readable: it read()s up to NMEA_SIZE bytes, splits sentences, verifies the checksum, logs them to
 * the NMEA track and sscanf()s $G?RMC / GGA / GLL / GSA fields into the position state.
 *
 * Input: the raw bytes the GPS stream delivers.
 */
#include "hfz_hcxnmealog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
static FILE *sink;
if(sink == NULL && (sink = fopen("/dev/null", "w")) == NULL) abort();
hfz_setup(sink, sink);
hfz_reset();
hfz_nmea_chunk(data, size);
return 0;
}
