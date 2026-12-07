/*
 * hcxdumptool.c pulled in as a library for the fuzz targets and the selftest.
 * See hfz_common.h for the approach. main() is renamed so the harness can provide its own entry.
 */
#ifndef HFZ_HCXDUMPTOOL_H
#define HFZ_HCXDUMPTOOL_H
#include "hfz_common.h"
#define main hcxdumptool_main
#include "../../hcxdumptool.c"
#undef main

static int hfz_ready;

/* One-time process setup: the sinks the handlers write to. fd_socket_tx gets the frames hcxdumptool
 * transmits in reply (send_80211_*), fd_pcapng the pcapng blocks it records (writeepb*); both are
 * write-only sinks, so keeping them across inputs carries no state. fd_socket_rx is the memfd each
 * record is loaded into before process_packet*() read()s it, exactly like a monitor socket read. */
static void hfz_setup(int txfd, int pcapngfd)
{
if(hfz_ready) return;
fd_socket_tx = txfd;
fd_pcapng = pcapngfd;
if((fd_socket_rx = memfd_create("hfz_rx", 0)) < 0) abort();
hfz_ready = 1;
}

/* Per-input reset: every list and counter the packet handlers mutate goes back to the state
 * main() leaves it in before the scan loop (init_lists() + init_values() + static initialisers). */
static void hfz_reset(void)
{
if(aplist != NULL)
	{
	close_lists();
	scanlist = NULL;
	aplist = aprglist = NULL;
	calist = NULL;
	}
if(init_lists() == false) abort();
hfz_clock_reset();
seed = 7;
init_values();
packetcount = 1;
beaconrcascancount = 0;
proberesponsercascancount = 0;
proberesponse1rcascancount = 0;
proberesponse2rcascancount = 0;
proberequestrcascancount = 0;
proberequestbcrxrcacount = 0;
proberequestdirxrcacount = 0;
proberesponsetxindex = 0;
beacontimestamp = 1;
seqcounter1 = seqcounter2 = seqcounter3 = seqcounter4 = 1;
errorcount = 0;
errortxcount = 0;
wanteventflag = 0;
apbeacon = false;
approberesponse = false;
scanlistindex = 0;
memset(epb, 0, sizeof(epb));
}
#endif
