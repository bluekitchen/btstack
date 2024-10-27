# L2CAP Test

Tools:
- l2cap_test.c
- l2cap_cbm_ecbm.c

PTS Dongle:
- L2CAP/CPU/* require BL654 dongle to configure LL features

# ICS
- 2_48a
- 2_48b

# IXIT

# Sequences
- L2CAP/COS/CED/BI-01-C: l2cap_test - (wait)
- L2CAP/COS/CED/BI-02-C: l2cap_test - (wait)
- L2CAP/COS/CED/BV-01-C: l2cap_test - c, d, t
- L2CAP/COS/CED/BV-03-C: l2cap_test - s, d, t
- L2CAP/COS/CED/BV-04-C: l2cap_test - d, t
- L2CAP/COS/CED/BV-05-C: l2cap_test - (wait)
- L2CAP/COS/CED/BV-07-C: l2cap_test - (wait)
- L2CAP/COS/CED/BV-08-C: l2cap_test - (wait)
- L2CAP/COS/CED/BV-09-C: l2cap_test - d, t
- L2CAP/COS/CED/BV-11-C: l2cap_test - (wait)
- L2CAP/COS/CED/BV-12-C: l2cap_test - (wait)
- L2CAP/COS/CED/BV-13-C: l2cap_test - 5 x ok
- L2CAP/COS/CFD/BV-01-C: l2cap_test - (wait)
- L2CAP/COS/CFD/BV-02-C: l2cap_test - (wait)
- L2CAP/COS/CFD/BV-03-C: l2cap_test - (wait)
- L2CAP/COS/CFD/BV-08-C: l2cap_test - c, d, t
- L2CAP/COS/CFD/BV-09-C: l2cap_test - c, T, d, t
- L2CAP/COS/CFD/BV-11-C: l2cap_test - (wait)
- L2CAP/COS/CFD/BV-12-C: l2cap_test - (wait)
- L2CAP/COS/CFD/BV-14-C: l2cap_test - (wait)
- L2CAP/COS/CID/BI-01-C: l2cap_test - confirm that no data is printed in console
- L2CAP/COS/IEX/BV-01-C: l2cap_test - c, d, t
- L2CAP/COS/IEX/BV-02-C: l2cap_test - (wait)
- L2CAP/COS/ECH/BV-01-C: (wait)
- L2CAP/COS/ECH/BV-02-C: l2cap_test - c, p, t
- L2CAP/COS/CFC/BV-01-C: S, yes
- L2CAP/COS/CFC/BV-02-C: s, yes
- L2CAP/COS/CFC/BV-03-C: yes
- L2CAP/COS/CFC/BV-04-C: yes
- L2CAP/COS/CFC/BV-05-C: b, b, yes
- L2CAP/COS/ECFC/BV-01: l2cap_cbm_ecbm - S
- L2CAP/COS/ECFC/BV-02: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/COS/ECFC/BV-03: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/COS/ECFC/BV-04: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/COS/ECFC/BV-05: l2cap_cbm_ecbm - S
- L2CAP/COS/ECFC/BV-06: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/COS/ECFC/BV-07: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/COS/ECFC/BV-08: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/CLS/CLR/BV-01-C: l2cap_test - c, u, t
- L2CAP/CLS/UCD/BV-01-C: l2cap_test - (wait)
- L2CAP/CLS/UCD/BV-02-C: l2cap_test - c, u, t
- L2CAP/CLS/UCD/BV-03-C: l2cap_test - c, P, u, t
- L2CAP/CLS/CID/BV-01-C: l2cap_test - c, d, ok, ok ...
- L2CAP/EXF/BV-07-C: (wait)

- L2CAP/CMC/BV-01: E, (wait)
- L2CAP/CMC/BV-02: E, (wait)
- L2CAP/CMC/BV-03: e, (wait)
- L2CAP/CMC/BV-07: e, (wait)
- L2CAP/CMC/BV-09: (wait)
- L2CAP/CMC/BV-10: e, P, c, d, t
- L2CAP/CMC/BV-12: P, yes
- L2CAP/CMC/BI-01: E, t
- L2CAP/CMC/BI-02: E, t
- L2CAP/CMC/BI-05: t
- L2CAP/CMC/BI-06: t
- L2CAP/FOC/BV-01: (wait)
- L2CAP/FOC/BV-02: (wait)
- L2CAP/FOC/BV-03: (wait)
- L2CAP/FOC/BV-04: E, f
- 
- L2CAP/FOC/BV-05: -> open PTS Support Ticket

- L2CAP/OFS/BV-01: s
- L2CAP/OFS/BV-02: (wait)
- L2CAP/OFS/BV-05: s
- L2CAP/OFS/BV-06: (wait)

- L2CAP/ERM... passed in 2018

- L2CAP/FIX/BV-01-C: c
- L2CAP/LE/CPU/BV-01: f
- L2CAP/LE/CPU/BV-02: a
- L2CAP/LE/CPU/BI-01: a
- L2CAP/LE/CPU/BI-02: (wait)
- L2CAP/LE/REJ/BI-02: (wait)
- L2CAP/LE/CFC/BV-01: b, yes 
- L2CAP/LE/CFC/BV-02: b
- L2CAP/LE/CFC/BV-03: b, s, yes
- L2CAP/LE/CFC/BV-04: B, yes
- L2CAP/LE/CFC/BV-05: (wait)
- L2CAP/LE/CFC/BV-06: s, s, s, s (slowly)
- L2CAP/LE/CFC/BV-07: m, c
- L2CAP/LE/CFC/BI-01: (wait)
- L2CAP/LE/CFC/BV-08: d
- L2CAP/LE/CFC/BV-09: (wait)
- L2CAP/LE/CFC/BV-10: b, yes
- L2CAP/LE/CFC/BV-11: (wait)
- L2CAP/LE/CFC/BV-12: b, yes
- L2CAP/LE/CFC/BV-13: (wait) 
- L2CAP/LE/CFC/BV-14: b, yes
- L2CAP/LE/CFC/BV-15: (wait)
- L2CAP/LE/CFC/BV-16: b, yes
- L2CAP/LE/CFC/BV-18: b, yes
- L2CAP/LE/CFC/BV-20: (wait)
- L2CAP/LE/CFC/BV-21: b, yes
- L2CAP/LE/CFC/BV-22: (wait)
- L2CAP/LE/CFC/BV-23: (wait)
- L2CAP/LE/CFC/BV-24: b, yes
- L2CAP/LE/CFC/BV-25: (wait)
- L2CAP/LE/CFC/BV-26: (wait)
- L2CAP/LE/CFC/BV-27: (wait)
- L2CAP/LE/CFC/BV-28: (wait)
- L2CAP/LE/CFC/BV-29: 5 x b
- L2CAP/LE/CFC/BV-30: (wait)
- L2CAP/LE/CFC/BV-31: yes
- L2CAP/LE/CFC/BI-02: (wait)

- L2CAP/LE/CID/BV-01-C: l2cap_cbm_ecbm - y, b, z, s
- L2CAP/LE/CID/BV-02-C: l2cap_cbm_ecbm - z, s
- L2CAP/LE/CID/BV-03-C: l2cap_cbm_ecbm - TODO
- L2CAP/LE/CID/BV-04-C: l2cap_cbm_ecbm - TODO
- L2CAP/LE/CID/BI-01-C: l2cap_cbm_ecbm - (wait) - confirm 8x that no data is shown in terminal

- L2CAP/ECFC/BV-01: l2cap_cbm_ecbm - d, status 0x65 = Refused PSM - PTS: Command not understood
- L2CAP/ECFC/BV-02: l2cap_cbm_ecbm - d
- L2CAP/ECFC/BV-03: l2cap_cbm_ecbm - s, s,
- L2CAP/ECFC/BV-04: l2cap_cbm_ecbm - D, status 0x65 = Refused PSM - PTS: 0x0002
- L2CAP/ECFC/BV-06: l2cap_cbm_ecbm - s, s
- L2CAP/ECFC/BV-07: l2cap_cbm_ecbm - m, then start PTS test, c
- L2CAP/ECFC/BI-01: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BI-02: l2cap_cbm_ecbm - m, PTS connects, c, t
- L2CAP/ECFC/BV-08: l2cap_cbm_ecbm - t
- L2CAP/ECFC/BV-09: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-10: l2cap_cbm_ecbm - d, status 0x66 = Security issue - PTS: 0x0005
- L2CAP/ECFC/BV-11: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-12: l2cap_cbm_ecbm - d, status 0x66 = Security issue - PTS: 0x0006
- L2CAP/ECFC/BV-13: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-14: l2cap_cbm_ecbm - d, status 0x66 = Security issue - PTS: 0x0007
- L2CAP/ECFC/BV-15: l2cap_cbm_ecbm - e (for LEVEL_2)
- L2CAP/ECFC/BV-16: l2cap_cbm_ecbm - d, s, status 0x67 = Resource issue - PTS: 0x0004
- L2CAP/ECFC/BV-17: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-18: l2cap_cbm_ecbm - d, status 0x0f = Unknown error - PTS: 0x0009
- L2CAP/ECFC/BV-19: l2cap_cbm_ecbm - d, status 0x0f = Unknown error - PTS: 0x000A 
- L2CAP/ECFC/BV-20: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-21: l2cap_cbm_ecbm - d, status 0x0f = Unknown error - PTS: 0x000B
- L2CAP/ECFC/BV-22: l2cap_cbm_ecbm - r
- L2CAP/ECFC/BV-23: l2cap_cbm_ecbm - S, S, (reconfigure), S, S
- L2CAP/ECFC/BI-03: l2cap_cbm_ecbm - t
- L2CAP/ECFC/BV-24: l2cap_cbm_ecbm - r, r
- L2CAP/ECFC/BV-25: l2cap_cbm_ecbm - S, S, S, S, S, S, (reconfigure), S, S, S, S, S, (reconfigure), S, S, S, S, S
- L2CAP/ECFC/BI-04: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-26: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-27: l2cap_cbm_ecbm - s
- L2CAP/ECFC/BV-27: l2cap_cbm_ecbm - s
- L2CAP/ECFC/BV-28: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-29: l2cap_cbm_ecbm - d,d, status = 0x0b == Duplicate CID
- L2CAP/ECFC/BV-30: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-31: l2cap_cbm_ecbm - d, status 0x66 = Security issue - PTS: 0x0008
- L2CAP/ECFC/BV-32: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-33: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-34: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-35: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BV-38: l2cap_cbm_ecbm - d, d, d
- L2CAP/ECFC/BV-39: l2cap_cbm_ecbm - d
- L2CAP/ECFC/BV-41: l2cap_cbm_ecbm - confirm receive of data
- L2CAP/ECFC/BV-43: l2cap_cbm_ecbm - C, enter passkey, (wait)
- L2CAP/ECFC/BV-44: l2cap_cbm_ecbm - C, (wait)

- L2CAP/ECFC/BI-05: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BI-06: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BI-07: l2cap_cbm_ecbm - (wait)
- L2CAP/ECFC/BI-08: l2cap_cbm_ecbm - (wait)

- L2CAP/TIM/BV-01-C: gatt_client_test -
- L2CAP/TIM/BV-03-C: l2cap_cbm_ecbm -
