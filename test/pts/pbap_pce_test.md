# PBAP PCE Test Notes

## Setup
- tool: `pbap_pce_test`
- assert TSPX_bd_addr_iut matches our addrewss
- required config flags: 
    - `ENABLE_L2CAP_ENHANCED_RETRANSMISSION_MODE`
    - `ENABLE_GOEP_L2CAP`

## ICS
- PCE 1.2.3: enable 2a_3 and 2b_3
- Not implemented/disbled:
  - 2/12, 2/12a, 9/12a: Contact image
  - 2/8 2/8a, 9/8: enhanced missed calls
  - 2/9, 2/9a, 9/9: BT-UCI
  - 2/10, 9/10, 9/10a BT-UID
  - 6/6, 13/6: Initiate authentication
   
## Test Cases
- PBAP/PCE/SGSIT/SERR/BV-01-C: a
- PBAP/PCE/SGSIT/ATTR/BV-02-C: a
- PBAP/PCE/SGSIT/OFFS/BV-01-C: a

- PBAP/PCE/CGSIT/SFC/BV-01-C: a

- PBAP/PCE/SSM/BV-01-C: a
- PBAP/PCE/SSM/BV-02-C: a, t
- PBAP/PCE/SSM/BV-06-C: a, p
- PBAP/PCE/SSM/BV-09-C: a
- PBAP/PCE/SSM/BV-10-C: a

- PBAP/PCE/PBD/BV-01: a, g
- PBAP/PCE/PBD/BV-04: a, d
- PBAP/PCE/PBD/BV-44: a, v,    eg,  ig,  og,  mg,  cg,  sg,  fg,  b, eg,  ig,  og,  mg,  cg
- PBAP/PCE/PBD/BV-45: a, v, V, eg,  ig,  og,  mg,  cg,  sg,  fg,  b  eg,  ig,  og,  mg,  cg
- PBAP/PCE/PBD/BV-46: a,       eg,  ig,  og,  mg,  cg,  sg,  fg,  b, eg,  ig,  og,  mg,  cg

- PBAP/PCE/PBB/BV-01-C: a, r
- PBAP/PCE/PBB/BV-02-C: a, r, h
- PBAP/PCE/PBB/BV-03-C: a, r, e, D
- PBAP/PCE/PBB/BV-05-C: a, v, u, l
- PBAP/PCE/PBB/BV-41-C: a, r, v,  eh,  ih,  oh,  mh,  ch,  sh,  fh,  R,  eh,  ih,  oh,  mh, ch
- PBAP/PCE/PBB/BV-42-C: a, r, v,  eh,  ih,  oh,  mh,  ch,  sh,  fh,  R,  eh,  ih,  oh,  mh, ch

- PBAP/PCE/PDF/BV-01-I: a, eg (download takes a while), ig, og, mg, cg, sg, fg, b, eg, ig, og, mg, cg, sg
- PBAP/PCE/PDF/BV-02-I: a, eg, (wait)
- PBAP/PCE/PDF/BV-04-I: a, eg, t
- PBAP/PCE/PDF/BV-06-I: a, z, eg, x (press x soon after starting download)

- PBAP/PCE/PBF/BV-01-I: a, r, j
- PBAP/PCE/PBF/BV-02-I: a, L
- PBAP/PCE/PBF/BV-03-I: a, r, hx (press x right after starting the list download)

- PBAP/PCE/GOEP/BC/BV-04-I: a, L
- PBAP/PCE/GOEP/CON/BV-01-C: a
- PBAP/PCE/GOEP/SRM/BV-05: a, g (wait)
  PBAP/PCE/GOEP/SRM/BV-07: a, g (wait)
- PBAP/PCE/GOEP/SRMP/BV-04: a, z, g (wait)
- PBAP/PCE/GOEP/SRMP/BV-05: a, Z, g (wait)
- PBAP/PCE/GOEP/SRMP/BV-06: a, g (wait)
- PBAP/PCE/GOEP/SRMP/BI-01: a, g

- IOPT/PBAP/PCE/CSGIT/SFV/BV-01: remove pairing (rm /tmp/btstack*), YES, a
- IOPT/PBAP/PCE/SDPR/BV-01: a,

## Tests for UCI + UID
- PBAP/PCE/PBB/BV-33-C: a, - ???
- PBAP/PCE/PBB/BV-34-C: a  - ???
- PBAP/PCE/PBB/BV-35-C: a  - ???
- PBAP/PCE/PBB/BV-36-C: a  - ???
- PBAP/PCE/PBB/BV-43-C: a  - a, ??? -- MTC: IUT did not use the appropriate type headers during the GET operation
- PBAP/PCE/PBD/BV-38: a, g -- MTC: no app parameter.
- PBAP/PCE/PBD/BV-39: a    - MTC FAIL: X-BT-UCI vCard Property bit not set
- PBAP/PCE/PBD/BV-40: a    - MTC FAIL: X-BT-UCI vCard Property bit not set
- PBAP/PCE/PBD/BV-41: a    - MTC FAIL: X-BT-UCI vCard Property bit not set
