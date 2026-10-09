## AVRCP Controller tests:
Tool: avrcp_test
Set PTS addres in pts/pts_addr.h

- AVRCP/CT/SGSIT/SERR/BV-01-C: (wait)
- AVRCP/CT/SGSIT/ATTR/BV-01-C: (wait)
- AVRCP/CT/SGSIT/ATTR/BV-02-C: (wait)
    + FAILURE: PTS 8.7.3 Build 6: does not find "Additional Protocol Descriptor List, Browsing Channel" although the SDP record is correct
- AVRCP/CT/SGSIT/ATTR/BV-04-C: (wait)
- AVRCP/CT/SGSIT/ATTR/BV-05-C: (wait)
- AVRCP/CT/SGSIT/ATTR/BV-06-C: (wait)
- AVRCP/CT/SGSIT/OFFS/BV-01-C: (wait)
- AVRCP/CT/SGSIT/OFFS/BV-01-C: (wait)

- AVRCP/CT/CGSIT/SFC/BV-01-C: OK, c, a

- AVRCP/CT/BGN/BV-01: Ta
    + FAILURE: PTS 8.7.3 Build 6: fails as the GetCapabilities from our AVRCP Controller is not expected
- AVRCP/CT/BGN/BV-02: TA
    * FAILURE: PTS 8.7.3 Build 6: fails as the GetCapabilities from our AVRCP Controller is not expected

- AVRCP/CT/CA/BV-01-C: c, d, #1, pQ
- AVRCP/CT/CA/BV-03-C: c, d, #1, pQ, pT, pQ, p1
- AVRCP/CT/CA/BV-05-C: c, #1, $
- AVRCP/CT/CA/BV-07-C: c, #1, $, 31, 33
- AVRCP/CT/CA/BV-09-C: c, #1, $, 31, 34
- AVRCP/CT/CA/BV-11-C: c, #1, $, 35
- AVRCP/CT/CA/BV-13-C: c, #1, $, 31, 32
- AVRCP/CT/CA/BV-15-C: c, #1, (auto disconnect), #1, /, 35
- AVRCP/CT/CA/BV-17-C: #1, y, (auto disconnect), #1, y, $, 35
- AVRCP/CT/CA/BV-18-C: #1, pQ, pW, $, 32
- AVRCP/CT/CA/BV-04-C: #1, $, 31, ok, 33
- AVRCP/CT/CA/BV-02-C: #1, $, 35
- AVRCP/CT/CA/BV-06-C: ##1, $, 35

- AVRCP/CT/CEC/BV-01-C: a, c
- AVRCP/CT/CEC/BV-02-C: (wait)

- AVRCP/CT/CFG/BV-01-C: q

- AVRCP/CT/CON/BV-01-C: a, c, d
- AVRCP/CT/CON/BV-03-C: D, C, A

- AVRCP/CT/CRC/BV-01-C: a, c, C, A
- AVRCP/CT/CRC/BV-02-C: (wait)

- AVRCP/CT/ICC/BV-01-C: w
- AVRCP/CT/ICC/BV-02-C: *

- AVRCP/CT/MCN/CB/BV-01-C: pp, pO, pQ
- AVRCP/CT/MCN/CB/BV-04-C: pp, pO, pQ, pT
- AVRCP/CT/MCN/CB/BV-07-C: pp, pO, pQ, pT, pQ, p1
- AVRCP/CT/MCN/CB/BV-12-C: pp, pO, pl
- AVRCP/CT/MCN/CB/BV-08-C: pp, pO, pQ
- AVRCP/CT/MCN/CB/BV-02-C: pp, pO, pQ, pW
- AVRCP/CT/MCN/CB/BV-03-C: pp, pO, pQ, pT
- AVRCP/CT/MCN/CB/BV-10-C: pp, pO,, pQ, pT, pQ, pi, pj
- AVRCP/CT/MCN/CB/BV-05-C: y, pp, pO, pQ, wait for "UIDS changed", pQ
- AVRCP/CT/MCN/CB/BV-06-C: pp, pO, pQ, pT, pQ, pi, p1
- AVRCP/CT/MCN/CB/BV-09-C: pp, pO, pQ, pT, pQ, pi, p1

- AVRCP/CT/MCN/NP/BV-01-C: pp, pO, pQ, pT, pQ, pi
- AVRCP/CT/MCN/NP/BV-03-C: pp, pO, pQ, pT, pQ, p5
- AVRCP/CT/MCN/NP/BV-05-C: pp, pO, pj
- AVRCP/CT/MCN/NP/BV-08-C: pp, pO, pj, p2
- AVRCP/CT/MCN/NP/BV-10-C: pp, pO, pL
- AVRCP/CT/MCN/NP/BV-11-C: pp, pO, pj, pr
- AVRCP/CT/MCN/NP/BV-12-C: pp, pO, pQ, pT, pQ, p5
- AVRCP/CT/MCN/NP/BV-13-C: pp, pO, pn, ps, p6
- AVRCP/CT/MCN/NP/BV-14-C: pp, pO, pj, l, wait for notification, pj, "yes"
- AVRCP/CT/MCN/NP/BV-15-C: pp, pO, pj, p2
- AVRCP/CT/MCN/NP/BV-16-C: pp, pO, pj
- AVRCP/CT/MCN/NP/BV-17-C: pp, pO, pQ, pT, pQ, pW, pQ, p7

- AVRCP/CT/MCN/SRC/BV-01-C: pp, pO, pn
- AVRCP/CT/MCN/SRC/BV-03-C: pp, pO, pn, ps
- AVRCP/CT/MCN/SRC/BV-05-C: pp, pO, pn, ps, p3
- AVRCP/CT/MCN/SRC/BV-07-C: pp, pO, pn, pS
- AVRCP/CT/MCN/SRC/BV-08-C: pp, pO, pn
- AVRCP/CT/MCN/SRC/BV-09-C: pp, pO, pn, ps
- AVRCP/CT/MCN/SRC/BV-10-C: pp, pO, pn, ps, pt
- AVRCP/CT/MCN/SRC/BV-11-C: pp, pO, pn, ps, p3

- AVRCP/CT/MDI/BV-01-C: r
- AVRCP/CT/MDI/BV-03-C: /

- AVRCP/CT/MPS/BV-01-C: pp, pI
- AVRCP/CT/MPS/BV-03-C: pp, pOpQ
- AVRCP/CT/MPS/BV-08-C: pp
- AVRCP/CT/MPS/BV-11-C: pp
- AVRCP/CT/MPS/BV-04-C: pp, "yes"
- AVRCP/CT/MPS/BV-05-C: pp, pI, 01
- AVRCP/CT/MPS/BV-06-C: 40-49,4a,4b,4c,4g,4h,4i,4j,4k,01,03,02, 0r, 04, 05, 0e, 06, 07, 4l, 4m, 4n, 4o, 4p, 4q, 4r, 4s, 0v
 
- AVRCP/CT/NFY/BV-01-C: i

- AVRCP/CT/PAS/BV-01-C: 60
- AVRCP/CT/PAS/BV-03-C: 65
- AVRCP/CT/PAS/BV-05-C: 61
- AVRCP/CT/PAS/BV-07-C: 66
- AVRCP/CT/PAS/BV-09-C: .
- AVRCP/CT/PAS/BV-11-C: z

- AVRCP/CT/PTH/BV-01-C: 40-49,4a,4b,4c,4g,4h,4i,4j,4k,01,03,02, 0r, 04, 05, 0e, 06, 07, 4l, 4m, 4n, 4o, 4p, 4q, 4r, 4s, 0v
- AVRCP/CT/PTH/BV-02-C: (Yes), 11, (wait 2sec), 2, 
                        (Yes), 12, (wait 2sec), 2,
                        (Yes), 13, (wait 2sec), 2,
                        (Yes), 14, (wait 2sec), 2,
                        (Yes), 15, (wait 2sec), 2,
                        (Yes), 16, (wait 2sec), 2,
                        (Yes), 17, (wait 2sec), 2,
                        (Yes), 18, (wait 2sec), 2,
                        (Yes), 19, (wait 2sec), 2,
                        (Yes), 10, (wait 2sec), 2

TODO: support press and hold for all supported passthrough commands
                        
- AVRCP/CT/PTT/BV-01-C: 40-49,4a,4b,4c,4g,4h,4i,4j,4k,01,03,02, 0r, 04, 05, 0e, 06, 07, 4l, 4m, 4n, 4o, 4p, 4q, 4r, 4s, 0v
- AVRCP/CT/PTT/BV-02-C: 40-49,4a,4b,4c,4g,4h,4i,4j,4k,01,03,02, 0r, 04, 05, 0e, 06, 07, 4l, 4m, 4n, 4o, 4p, 4q, 4r, 4s, 0v // also, 
- AVRCP/CT/PTT/BV-03-C: 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 4a, 4b, 4c, 4d, 4e, 4f, 4g, 4h, 4i, 4j, 4k, 4l, 4m, 4n, 4o, 4p, 4r, 4s, Ta
- AVRCP/CT/PTT/BV-04-C: 5a, 5b, 5c, 5d, 5e, 5f, 5g, 5h, 5i, 5j, 5k, 5l, 5m, 5n, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 4a, 4b, 4c, 4i, 4j, 5o, 5p, 4k, 4n, 4o, 4p, 4r, 4s, Ta
 
TODO: support press and hold for all supported passthrough commands

- AVRCP/CT/PTT/BV-05-C:  (Yes), 11, (wait 2sec), 2, 
                        (Yes), 12, (wait 2sec), 2,
                        (Yes), 13, (wait 2sec), 2,
                        (Yes), 14, (wait 2sec), 2,
                        (Yes), 15, (wait 2sec), 2,
                        (Yes), 16, (wait 2sec), 2,
                        (Yes), 17, (wait 2sec), 2,
                        (Yes), 18, (wait 2sec), 2,
                        (Yes), 19, (wait 2sec), 2,
                        (Yes), 10, (wait 2sec), 2


- AVRCP/CT/RCR/BV-01-C: /  (make sure that max num fragments is greater then 0, otherwise call '\')

TODO: abort?

- AVRCP/CT/RCR/BV-03-C: \ (toggle max num fragments to 0), /

- AVRCP/CT/VLH/BI-01-C: v, R0
- AVRCP/CT/VLH/BI-04-C: v, (Confirmation expected)
- AVRCP/CT/VLH/BV-01-C: R0
- AVRCP/CT/VLH/BV-03-C: v
- AVRCP/CT/VLH/BI-04-I: no dialog - v
- AVRCP/CT/VLH/BI-05-C: no dialog - R5
- AVRCP/CT/VLH/BV-06-C: v, R0, R1, R2
- AVRCP/CT/VLH/BV-07-C: v, R0, R1, R2


## AVRCP Target tests:

- AVRCP/TG/SGSIT/SERR/BV-01-C: (wait)
- AVRCP/TG/SGSIT/ATTR/BV-01-C: (wait)
- AVRCP/TG/SGSIT/ATTR/BV-02-C: (wait)
- AVRCP/TG/SGSIT/ATTR/BV-03-C: (wait)
- AVRCP/TG/SGSIT/ATTR/BV-05-C: (wait)
- AVRCP/TG/SGSIT/ATTR/BV-06-C: (wait)
- AVRCP/TG/SGSIT/OFFS/BV-03-C: (wait)
- AVRCP/TG/SGSIT/OFFS/BV-04-C: (wait)

- AVRCP/TG/CGSIT/SFC/BV-02-C: b, c

- AVRCP/TG/BGN/BV-01-C: (wait)
- AVRCP/TG/BGN/BV-02-C: (wait)

- AVRCP/TG/CEC/BV-01-C: (wait)
- AVRCP/TG/CEC/BV-02-C: b, c

- AVRCP/TG/CFG/BI-01-C : (wait)
- AVRCP/TG/CFG/BV-02-C : (wait)

- AVRCP/TG/CON/BV-02-C: b, c, d
- AVRCP/TG/CON/BV-04-C: C, B
- AVRCP/TG/CON/BV-05-C: b, c, d

- AVRCP/TG/CRC/BV-01-C: (wait)
- AVRCP/TG/CRC/BV-02-C: b, c, C

- AVRCP/TG/ICC/BV-01-C: (wait)
- AVRCP/TG/ICC/BV-02-C: (wait)

- AVRCP/TG/INV/BI-01-C: (wait)
- AVRCP/TG/INV/BI-02-C: (wait)

- AVRCP/TG/MCN/CB/BV-02-C: (wait)
- AVRCP/TG/MCN/CB/BV-03-C: (wait)
- AVRCP/TG/MCN/CB/BV-05-C: (wait)
- AVRCP/TG/MCN/CB/BV-06-C: (wait)
- AVRCP/TG/MCN/CB/BV-08-C: (wait)
- AVRCP/TG/MCN/CB/BV-10-C: (wait)
- AVRCP/TG/MCN/CB/BV-11-C: ta
- AVRCP/TG/MCN/CB/BV-13-C: (wait)
- AVRCP/TG/MCN/CB/BV-01-C: (wait)
- AVRCP/TG/MCN/CB/BV-14-C: (wait)
- AVRCP/TG/MCN/CB/BV-15-C: (wait)
- AVRCP/TG/MCN/CB/BV-04-C: (wait)
    + Note: On Play Item, the track is only added to now playing list. Controller command is automatically accepted.  
- AVRCP/TG/MCN/CB/BV-16-C: (wait)
- AVRCP/TG/MCN/CB/BV-17-C: (wait)
- AVRCP/TG/MCN/CB/BI-01-C: (wait)
- AVRCP/TG/MCN/CB/BI-02-C: (wait)
    + Note: Set \GENRES in TSPX_empty_folder    
- AVRCP/TG/MCN/CB/BI-03-C: (wait)
- AVRCP/TG/MCN/CB/BI-04-C: (wait)
- AVRCP/TG/MCN/CB/BI-05-C: (wait)
 <!-- AVRCP/TG/MCN/CB/BV-07-C or AVRCP/TG/MCN/CB/BI-08-C, in this case 7_43a is selected -->


- AVRCP/TG/MCN/NP/BI-01-C: (wait)
- AVRCP/TG/MCN/NP/BI-02-C: (wait)
- AVRCP/TG/MCN/NP/BV-01-C: (wait)
- AVRCP/TG/MCN/NP/BV-02-C: (wait)
- AVRCP/TG/MCN/NP/BV-03-C: (wait)
- AVRCP/TG/MCN/NP/BV-04-C: (wait)
- AVRCP/TG/MCN/NP/BV-05-C: (wait)
- AVRCP/TG/MCN/NP/BV-06-C: p8
- AVRCP/TG/MCN/NP/BV-07-C: ta
- AVRCP/TG/MCN/NP/BV-09-C: p8
- AVRCP/TG/MCN/NP/BV-11-C: (wait)
- AVRCP/TG/MCN/NP/BV-01-C: p8
- AVRCP/TG/MCN/NP/BV-08-C: (wait)
- AVRCP/TG/MCN/NP/BV-03-C: (wait)
    <!-- Note: PTS sends SERCH cmd with wron param_length param, remove code check in avrcp_browsing_target.c 254-258 -->
- AVRCP/TG/MCN/NP/BV-10-C: pb, tp
- AVRCP/TG/MCN/NP/BV-05-C: t8
- AVRCP/TG/MCN/NP/BV-12-C: (wait)
- AVRCP/TG/MCN/NP/BV-13-C: (wait)

<!-- Note: PTS sends SERCH cmd with wron param_length param, remove code check in avrcp_browsing_target.c 254-258 -->
- AVRCP/TG/MCN/SRC/BV-01-C: (wait)
- AVRCP/TG/MCN/SRC/BV-02-C: (wait)
- AVRCP/TG/MCN/SRC/BV-03-C: (wait)
- AVRCP/TG/MCN/SRC/BV-04-C: (wait)
- AVRCP/TG/MCN/SRC/BV-05-C: (wait)
- AVRCP/TG/MCN/SRC/BV-06-C: (wait)
- AVRCP/TG/MCN/SRC/BV-07-C: (wait)
- AVRCP/TG/MCN/SRC/BV-08-C: (wait)

- AVRCP/TG/MDI/BV-02-C: (wait)
- AVRCP/TG/MDI/BV-04-C: (wait)
- AVRCP/TG/MDI/BV-05-C: (wait)

- AVRCP/TG/MPS/BI-01-C: (wait)
- AVRCP/TG/MPS/BI-02-C: (wait)
- AVRCP/TG/MPS/BV-02-C: (wait)
- AVRCP/TG/MPS/BV-04-C: (wait)
    + AVRCP/TG/MPS/BV-05-C: (wait)
- AVRCP/TG/MPS/BV-06-C: (wait)
    + AVRCP/TG/MPS/BV-07-C: (wait)
- AVRCP/TG/MPS/BV-09-C: (wait)
    + AVRCP/TG/MPS/BV-10-C: (wait)
- AVRCP/TG/MPS/BV-12-C: (wait)
- AVRCP/TG/MPS/BV-01-C: (Confirmation expected)
- AVRCP/TG/MPS/BV-08-C: (Confirmation expected)
- AVRCP/TG/MPS/BV-03-C: (Confirmation expected)


- AVRCP/TG/NFY/BI-01-C : (wait)
- AVRCP/TG/NFY/BV-02-C : tt
- AVRCP/TG/NFY/BV-04-C : t0, (OK)
- AVRCP/TG/NFY/BV-05-C : ts, (OK)
- AVRCP/TG/NFY/BV-06-C : td, p8, (OK)
    + Note: disable get media players on connection establishment, this confuses PTS
- AVRCP/TG/NFY/BV-07-C : td, p8, p9, (OK)
    + Note: disable get media players on connection establishment, this confuses PTS
- AVRCP/TG/NFY/BV-08-C : ts, (OK)

- AVRCP/TG/PTT/BV-01-I : (Confirmation expected)
- AVRCP/TG/PTT/BV-02-I : (Confirmation expected)
- AVRCP/TG/PTT/BV-03-I : (Confirmation expected)
- AVRCP/TG/PTT/BV-04-I : (Confirmation expected)
- AVRCP/TG/PTT/BV-05-I : (Confirmation expected)

- AVRCP/TG/RCR/BV-02-C : tl
- AVRCP/TG/RCR/BV-04-C : tl

- AVRCP/TG/VLH/BI-01-C: (wait)
- AVRCP/TG/VLH/BI-02-C: (wait)
- AVRCP/TG/VLH/BV-02-C: (wait)
- AVRCP/TG/VLH/BV-04-C: tv
- AVRCP/TG/VLH/BV-01-C: tv
- AVRCP/TG/VLH/BV-03-C: R5, (OK), (Confirmation expected)

## AVRCP IOPT tests:

- IOPT/CL/AVRCP-CT/SFC/BV-03-I : 
    - desktop: delete link key: rm /tmp/btstack_*
    - PTS: click OK on presented dialog
    - desktop: restart test program ./avrcp_test
    - PTS: click Yes on presented Dialog
    - desktop: a, c
    

IOPT/CL/AVRCP-TG/SFC/BV-04-I :
    - desktop: delete link key: rm /tmp/btstack_*
    - PTS: click OK on presented dialog
    - desktop: restart test program ./avrcp_test
    - PTS: click Yes on presented Dialog
    - desktop: b, c

