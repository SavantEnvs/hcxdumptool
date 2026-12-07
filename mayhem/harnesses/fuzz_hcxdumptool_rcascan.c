/*
 * Fuzz target: hcxdumptool's radio channel assignment scan (--rcascan), process_packet_rcascan().
 *
 * nl_scanloop_rcascan() calls process_packet_rcascan() for each frame read off the monitor socket:
 * it walks the radiotap present bitmap (get_radiotapfield: frequency, RSSI) and parses beacons and
 * probe responses (process80211beacon_rcascan / process80211proberesponse_rcascan, get_tags) into
 * the AP list. --rcascan=a (active) is set, as the CLI would.
 *
 * Input: records of [u16le length][radiotap header + 802.11 frame] (hfz_common.h), processed in
 * order against the same AP list; everything is reset before the next input.
 */
#include "hfz_hcxdumptool.h"

static void hfz_one_frame(const uint8_t *frame, size_t len)
{
hfz_load_fd(fd_socket_rx, frame, len);
process_packet_rcascan();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
static int sink = -1;
if(sink < 0 && (sink = open("/dev/null", O_WRONLY)) < 0) abort();
hfz_setup(sink, sink);
hfz_reset();
rcascanmode = RCASCAN_ACTIVE;
hfz_for_each_record(data, size, hfz_one_frame);
return 0;
}
