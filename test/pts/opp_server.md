# OPP Server

We don't use 'Send SRMP Header', 

## Tool: opp_server_demo
- OPP/SR/OPH/BV-01-I: wait
- OPP/SR/OPH/BV-02-I: wait
- OPP/SR/OPH/BV-03-I: wait
- OPP/SR/OPH/BV-04-I: wait 
- OPP/SR/OPH/BV-05-I: p
- OPP/SR/OPH/BV-07-I: wait
- OPP/SR/OPH/BV-08-I: wait 
- OPP/SR/OPH/BV-09-I: p
- OPP/SR/OPH/BV-11-I: wait
- OPP/SR/OPH/BV-12-I: wait 
- OPP/SR/OPH/BV-13-I: p
- OPP/SR/OPH/BV-15-I: wait
- OPP/SR/OPH/BV-16-I: wait
- OPP/SR/OPH/BV-17-I: wait
- OPP/SR/OPH/BV-21-I: pp (refused due to media type)
- OPP/SR/OPH/BV-23-I: wait
- OPP/SR/OPH/BV-24-I: wait
- OPP/SR/OPH/BV-25-I: wait
- OPP/SR/OPH/BV-26-I: wait
- OPP/SR/OPH/BV-31-I: wait
- OPP/SR/OPH/BV-32-I: wait
- OPP/SR/OPH/BV-33-I: wait
- OPP/SR/OPH/BV-34-I: wait 

- OPP/SR/BCP/BV-01-I: wait
- OPP/SR/BCP/BV-03-I: wait
- OPP/SR/BCP/BV-04-I: wait
- OPP/SR/BCP/BV-05-I: wait

- OPP/SR/BCE/BV-01-I: wait
- OPP/SR/BCE/BV-03-I: wait
- OPP/SR/BCE/BV-04-I: wait
- OPP/SR/BCE/BV-05-I: d
- OPP/SR/BCE/BV-05-I: p
- OPP/SR/BCE/BV-05-I: p
- 
- OPP/SR/GOEP/CON/BV-02-C: wait

- OPP/SR/GOEP/BC/BV-01-I: wait
- OPP/SR/GOEP/BC/BV-03-I: wait

- OPP/SR/GOEP/BC/ROP/BV-01-I: wait
- OPP/SR/GOEP/BC/ROP/BV-02-I: wait

- OPP/SR/GOEP/SRM/BI-02-C: wait
- OPP/SR/GOEP/SRM/BI-03-C: wait
- OPP/SR/GOEP/SRM/BV-04-C: wait
- OPP/SR/GOEP/SRM/BI-05-C: wait
- OPP/SR/GOEP/SRM/BV-08-C: wait

- OPP/SR/GOEP/SRMP/BV-02-C: wait

- OPP/SR/SGSIT/ATTR/BV-01-C: wait
- OPP/SR/SGSIT/ATTR/BV-02-C: wait
- OPP/SR/SGSIT/ATTR/BV-03-C: wait
- OPP/SR/SGSIT/ATTR/BV-04-C: wait
- OPP/SR/SGSIT/ATTR/BV-05-C: wait
- OPP/SR/SGSIT/OFFS/BV-01-C: wait
- OPP/SR/SGSIT/SERR/BV-01-C: wait

# Info
- Filetype - PTS does not seem to send file type. INFO

## ToDo:
- TODO: emit event on ABORT by client, print in demo
  - OPP/SR/OPH/BV-27-I: NOT IMPLEMENTED - OBEX PUSH with Abort.
  - OPP/SR/OPH/BV-22-I: 2 MB file, probably ok, just wait
