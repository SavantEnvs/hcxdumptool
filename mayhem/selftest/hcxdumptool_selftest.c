/*
 * Functional selftest for hcxdumptool's frame processing (built with the project's normal flags).
 *
 *   hcxdumptool_selftest <packet|rcascan> <frames file>
 *
 * Feeds the [u16le len][radiotap+802.11] records of <frames file> through process_packet() (or
 * process_packet_rcascan()) with the deterministic clock, then prints the resulting state: the AP
 * and client lists hcxdumptool built, its counters, and the exact bytes it wrote to the pcapng dump
 * and transmitted as replies (length + FNV-1a). mayhem/test.sh diffs this against golden output.
 */
#include "../harnesses/hfz_hcxdumptool.h"
#include "selftest_common.h"

static int mode_rcascan;

static void st_frame(const uint8_t *f, size_t l)
{
hfz_load_fd(fd_socket_rx, f, l);
if(mode_rcascan) process_packet_rcascan();
else process_packet();
}

int main(int argc, char **argv)
{
size_t len, i;
uint8_t *data;
int txfd, pcapfd;
if(argc != 3) { fprintf(stderr, "usage: %s packet|rcascan <frames>\n", argv[0]); return 2; }
mode_rcascan = strcmp(argv[1], "rcascan") == 0;
data = st_read_file(argv[2], &len);
if((txfd = memfd_create("st_tx", 0)) < 0 || (pcapfd = memfd_create("st_pcapng", 0)) < 0) return 2;
hfz_setup(txfd, pcapfd);
hfz_reset();
if(mode_rcascan) rcascanmode = RCASCAN_ACTIVE;
hfz_for_each_record(data, len, st_frame);

printf("packetcount=%llu errorcount=%u errortxcount=%u\n", (unsigned long long)packetcount, errorcount, errortxcount);
if(mode_rcascan)
	printf("beacons=%llu proberesponses=%llu ap_discovered=%llu ap_responded=%llu probereq_bc=%llu probereq_directed=%llu\n",
		(unsigned long long)beaconrcascancount, (unsigned long long)proberesponsercascancount,
		(unsigned long long)proberesponse1rcascancount, (unsigned long long)proberesponse2rcascancount,
		(unsigned long long)proberequestbcrxrcacount, (unsigned long long)proberequestdirxrcacount);
for(i = 0; i < APLIST_MAX; i++)
	{
	apdata_t *ap = (aplist + i)->apdata;
	if((aplist + i)->tsakt == 0) break;
	printf("ap[%zu] ", i);
	st_mac("maca", ap->maca);
	printf(" essid=\"%.*s\" essidlen=%u channel=%u rtfrequency=%u rtrssi=%d privacy=%c akm=%u pcs=%u gcs=%u mfp=%u pmkid=%c m1=%c m1m2=%c m1m2m3=%c beacon=%d proberesponse=%d\n",
		ap->essidlen > ESSID_MAX ? ESSID_MAX : ap->essidlen, ap->essid, ap->essidlen, ap->channel, ap->rtfrequency, (s8)ap->rtrssi,
		ap->privacy ? ap->privacy : '-', ap->akm, ap->pcs, ap->gcs, ap->mfp,
		ap->pmkid ? ap->pmkid : '-', ap->m1 ? ap->m1 : '-', ap->m1m2 ? ap->m1m2 : '-', ap->m1m2m3 ? ap->m1m2m3 : '-',
		ap->beacon, ap->proberesponse);
	}
for(i = 0; i < CALIST_MAX; i++)
	{
	cadata_t *ca = (calist + i)->cadata;
	if((calist + i)->tsakt == 0) break;
	printf("client[%zu] ", i);
	st_mac("macc", ca->macc);
	printf(" ");
	st_mac("maca", ca->maca);
	printf("\n");
	}
st_dump_fd("pcapng", pcapfd);
st_dump_fd("tx", txfd);
return 0;
}
