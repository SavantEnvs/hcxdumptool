#!/usr/bin/env python3
"""Generate the committed starter seeds for the four fuzz targets (and the selftest frames).

Run from the repo root: python3 mayhem/tools/gen_seeds.py
Record format of the packet targets: [u16le length][radiotap header + 802.11 frame] ...
hcxnmealog_packet: the first record is a chunk of the NMEA 0183 stream.
"""
import os
import struct

AP = bytes.fromhex("020000a1b2c3")
CL = bytes.fromhex("02000011aa22")
BC = b"\xff" * 6
ESSID = b"MayhemAP"

# radiotap: present = CHANNEL(0x08) | DBM_ANTSIGNAL(0x20); channel 2437 MHz (ch 6), flags; rssi -60
RT = struct.pack("<BBHI", 0, 0, 14, 0x28) + struct.pack("<HH", 2437, 0x00A0) + bytes([0xC4, 0])

RSN = bytes([48, 20]) + bytes.fromhex("0100" "000fac04" "0100000fac04" "0100000fac02" "0000")


def ie(t, v):
    return bytes([t, len(v)]) + v


def mgmt(subtype, a1, a2, a3):
    return bytes([subtype << 4, 0]) + b"\x00\x00" + a1 + a2 + a3 + b"\x10\x00"


def beacon_body():
    return (b"\x00" * 8 + b"\x64\x00" + b"\x11\x04" + ie(0, ESSID)
            + ie(1, bytes.fromhex("82848b960c121824")) + ie(3, b"\x06") + RSN)


def beacon(addr1=BC):
    return RT + mgmt(8, addr1, AP, AP) + beacon_body()


def proberesponse():
    return RT + mgmt(5, CL, AP, AP) + beacon_body()


def proberequest(directed=True):
    a1 = AP if directed else BC
    a3 = AP if directed else BC
    return RT + mgmt(4, a1, CL, a3) + ie(0, ESSID if directed else b"") + ie(1, bytes.fromhex("82848b96"))


def authentication():
    return RT + mgmt(11, AP, CL, AP) + b"\x00\x00\x01\x00\x00\x00"


def associationrequest():
    return RT + mgmt(0, AP, CL, AP) + b"\x11\x04\x0a\x00" + ie(0, ESSID) + ie(1, bytes.fromhex("82848b96")) + RSN


def action():
    return RT + mgmt(13, AP, CL, AP) + bytes.fromhex("0304000000")


def eapol(fromap, keyinfo, nonce_byte, mic_byte, keydata):
    fc = bytes([0x08, 0x02 if fromap else 0x01])
    if fromap:
        hdr = fc + b"\x00\x00" + CL + AP + AP + b"\x20\x00"
    else:
        hdr = fc + b"\x00\x00" + AP + CL + AP + b"\x20\x00"
    llc = bytes.fromhex("aaaa03000000888e")
    key = (bytes([2]) + struct.pack(">HH", keyinfo, 16) + struct.pack(">Q", 1)
           + bytes([nonce_byte]) * 32 + b"\x00" * 16 + b"\x00" * 8 + b"\x00" * 8
           + bytes([mic_byte]) * 16 + struct.pack(">H", len(keydata)) + keydata)
    body = bytes([2, 3]) + struct.pack(">H", len(key)) + key
    return RT + hdr + llc + body


def m1():
    pmkid = bytes.fromhex("dd14000fac04") + bytes(range(16))
    return eapol(True, 0x008A, 0x11, 0x00, pmkid)


def m2():
    return eapol(False, 0x010A, 0x22, 0x33, RSN)


def nullframe():
    return RT + bytes([0x48, 0x01]) + b"\x00\x00" + AP + CL + AP + b"\x30\x00"


def rec(*frames):
    return b"".join(struct.pack("<H", len(f)) + f for f in frames)


def nmea(body):
    cs = 0
    for c in body.encode():
        cs ^= c
    return "$%s*%02X" % (body, cs)


GGA = nmea("GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,")
RMC = nmea("GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W")
GLL = nmea("GPGLL,4916.45,N,12311.12,W,225444,A")
GSA = nmea("GPGSA,A,3,04,05,,09,12,,,24,,,,,2.5,1.3,2.1")


def write(target, name, data):
    d = os.path.join("mayhem", target, "testsuite")
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, name), "wb") as f:
        f.write(data)


def main():
    pkt = {
        "beacon": rec(beacon()),
        "proberesponse": rec(proberesponse()),
        "proberequest_directed": rec(proberequest(True)),
        "proberequest_undirected": rec(proberequest(False)),
        "auth_assoc": rec(authentication(), associationrequest()),
        "eapol_m1_m2": rec(beacon(), m1(), m2()),
        "action_null": rec(action(), nullframe()),
        "sequence": rec(beacon(), proberequest(True), authentication(), associationrequest(), m1(), m2(), nullframe()),
    }
    for n, d in pkt.items():
        write("hcxdumptool_packet", n, d)
    write("hcxdumptool_rcascan", "beacon", rec(beacon()))
    write("hcxdumptool_rcascan", "proberesponse", rec(proberesponse()))
    write("hcxdumptool_rcascan", "mixed", rec(beacon(), proberequest(False), proberesponse()))
    stream = "\r\n".join([GGA, RMC, GLL, GSA]) + "\r\n"
    write("hcxnmealog_nmea", "all", stream.encode())
    write("hcxnmealog_nmea", "gga", (GGA + "\r\n").encode())
    write("hcxnmealog_nmea", "rmc", (RMC + "\r\n").encode())
    fix = (GGA + "\r\n" + GSA + "\r\n").encode()
    write("hcxnmealog_packet", "proberesponse", rec(fix, proberesponse()))
    write("hcxnmealog_packet", "beacon_bc", rec(fix, beacon(), proberesponse()))


if __name__ == "__main__":
    main()
