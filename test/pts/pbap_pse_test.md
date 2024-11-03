# PBAP PSE Test Notes

## Setup
- tool: `pbap_server_demo`
- assert TSPX_bd_addr_iut matches our addrewss
- required config flags:
    - `ENABLE_L2CAP_ENHANCED_RETRANSMISSION_MODE`
    - `ENABLE_GOEP_L2CAP`

## ICS
- PSE 1.2.3: enable 2a_3 and 2b_3
- Not implemented/disbled:
    - 9/12a: Contact image
    - 9/8: enhanced missed calls
    - 9/9: BT-UCI
    - 9/10, 9/10a BT-UID
    - 13/6: Initiate authentication

## Sequences
PBAP/PSE/PBD/BV-05-C: a
PBAP/PSE/PBD/BV-07-C: b
PBAP/PSE/PBD/BV-08-C: c, d
PBAP/PSE/PBD/BV-09-C: c
PBAP/PSE/PBD/BV-10-C: c, d
PBAP/PSE/PBD/BV-19-C: e
PBAP/PSE/PBD/BV-16-C: ok
PBAP/PSE/PBD/BV-17-C: ok

PBAP/PSE/PBD/BV-20-C: 
PBAP/PSE/PBD/BV-21
PBAP/PSE/PBD/BV-22
PBAP/PSE/PBD/BV-23
PBAP/PSE/PBD/BV-29
PBAP/PSE/PBD/BV-30
PBAP/PSE/PBD/BV-31
PBAP/PSE/PBD/BV-32
PBAP/PSE/PBD/BV-33
PBAP/PSE/PBD/BV-34
PBAP/PSE/PBD/BV-35

## Reset and return newMissed Calls - all fail. Unnclear what value to return when
PBAP/PSE/PBD/BV-20-C: a
PBAP/PSE/PBD/BV-21-C: a
PBAP/PSE/PBD/BV-22-C: a
PBAP/PSE/PBD/BV-23-C: a
PBAP/PSE/PBD/BV-24-C: a
PBAP/PSE/PBD/BV-25-C: a


