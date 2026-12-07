/*
 * Functional selftest for hcxnmealog (built with the project's normal flags).
 *
 *   hcxnmealog_selftest nmea <nmea stream file>
 *   hcxnmealog_selftest packet <records file>   (first record NMEA, then radiotap+802.11 frames)
 *
 * Runs the tool's own process_nmea0183()/process_packet() with the deterministic clock and prints
 * the resulting GPS state, the AP list, and the exact NMEA track and TSV lines hcxnmealog wrote.
 * mayhem/test.sh diffs this against golden output.
 */
#include "../harnesses/hfz_hcxnmealog.h"
#include "selftest_common.h"

static int st_index;

static void st_record(const uint8_t *b, size_t l)
{
if(st_index++ == 0) hfz_nmea_chunk(b, l);
else hfz_frame(b, l);
}

static void st_cat(const char *label, FILE *f)
{
char line[4096];
fflush(f);
rewind(f);
while(fgets(line, sizeof(line), f) != NULL)
	{
	line[strcspn(line, "\r\n")] = 0;
	printf("%s: %s\n", label, line);
	}
}

int main(int argc, char **argv)
{
size_t len, i;
uint8_t *data;
FILE *nmea, *tsv;
if(argc != 3) { fprintf(stderr, "usage: %s nmea|packet <file>\n", argv[0]); return 2; }
data = st_read_file(argv[2], &len);
if((nmea = tmpfile()) == NULL || (tsv = tmpfile()) == NULL) return 2;
hfz_setup(nmea, tsv);
hfz_reset();
if(strcmp(argv[1], "nmea") == 0) hfz_nmea_chunk(data, len);
else { st_index = 0; hfz_for_each_record(data, len, st_record); }

printf("nmeapackets=%u packets=%u fix=%d lat=%.4f lon=%.4f latitude=%.5f longitude=%.5f altitude=%.1f%c speed=%.1f pdop=%.1f hdop=%.1f vdop=%.1f ns=%c ew=%c\n",
	nmeapacketcount, packetcount, fix, lat, lon, latitude, longitude, altitude, altitudeunit ? altitudeunit : '-',
	speed, pdop, hdop, vdop, ns ? ns : '-', ew ? ew : '-');
for(i = 0; i < APLIST_MAX; i++)
	{
	apdata_t *ap = (aplist + i)->apdata;
	if((aplist + i)->tsakt == 0) break;
	printf("ap[%zu] ", i);
	st_mac("maca", (aplist + i)->maca);
	printf(" essid=\"%.*s\" channel=%d frequency=%u rssi=%d encmode=%s rsnie=%08x wpaie=%08x\n",
		ap->essidlen > ESSID_MAX ? ESSID_MAX : ap->essidlen, ap->essid, ap->channel, ap->frequency, (s8)ap->rssi,
		ap->encmode ? ap->encmode : "-", ap->rsnie, ap->wpaie);
	}
st_cat("nmea", nmea);
st_cat("tsv", tsv);
return 0;
}
