/*
 * Fuzz target: hcxdumptool's main capture/attack path, process_packet().
 *
 * In the tool, nl_scanloop() calls process_packet() whenever the AF_PACKET monitor socket
 * (fd_socket_rx) is readable; process_packet() read()s one radiotap+802.11 frame and dispatches it
 * to the beacon / probe request / probe response / authentication / (re)association / action /
 * control / null / EAPOL (M1-M4, EAP) handlers, which parse the frame's IEs and keys, update the
 * AP/client lists, write pcapng blocks and send reply frames.
 *
 * Input: records of [u16le length][radiotap header + 802.11 frame] (hfz_common.h). Records of one
 * input are processed in order against the same lists, so multi-frame exchanges (auth -> assoc ->
 * EAPOL M1 -> M2) are reachable; everything is reset before the next input.
 */
#include "hfz_hcxdumptool.h"

static void hfz_one_frame(const uint8_t *frame, size_t len)
{
hfz_load_fd(fd_socket_rx, frame, len);
process_packet();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
static int sink = -1;
if(sink < 0 && (sink = open("/dev/null", O_WRONLY)) < 0) abort();
hfz_setup(sink, sink);
hfz_reset();
hfz_for_each_record(data, size, hfz_one_frame);
return 0;
}
