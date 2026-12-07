/* Helpers shared by the selftests: read a seed file, hash/dump a memfd. */
#ifndef SELFTEST_COMMON_H
#define SELFTEST_COMMON_H
#include <sys/stat.h>

static uint8_t *st_read_file(const char *path, size_t *len)
{
FILE *f = fopen(path, "rb");
uint8_t *buf;
long n;
if(f == NULL) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
fseek(f, 0, SEEK_END);
n = ftell(f);
fseek(f, 0, SEEK_SET);
buf = malloc(n > 0 ? (size_t)n : 1);
if(buf == NULL || fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "cannot read %s\n", path); exit(2); }
fclose(f);
*len = (size_t)n;
return buf;
}

/* FNV-1a over the whole content of fd; prints "<label>_bytes=N <label>_fnv=HEX". */
static void st_dump_fd(const char *label, int fd)
{
struct stat st;
uint8_t buf[4096];
uint32_t h = 2166136261u;
ssize_t n, i;
off_t off = 0;
if(fstat(fd, &st) != 0) exit(2);
while((n = pread(fd, buf, sizeof(buf), off)) > 0)
	{
	for(i = 0; i < n; i++) { h ^= buf[i]; h *= 16777619u; }
	off += n;
	}
printf("%s_bytes=%lld %s_fnv=%08x\n", label, (long long)st.st_size, label, h);
}

static void st_mac(const char *label, const uint8_t *m)
{
printf("%s=%02x%02x%02x%02x%02x%02x", label, m[0], m[1], m[2], m[3], m[4], m[5]);
}
#endif
