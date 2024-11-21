## Tool: avdtp_source_test

- A2DP/SRC/AS/BV-01-C : d, g, s, o, m, (confirm)
- A2DP/SRC/AS/BV-02-I : d, g, s, o, m
- A2DP/SRC/AS/BV-03-I : d, g, s, o, m, d, g, s, o, m

- A2DP/SRC/AS/BV-04-C: d, z 3, g, s, o, m
- A2DP/SRC/AS/BV-05-C: d, z 3, g, s, o, m
        *  case AVDTP_CODEC_MPEG_2_4_AAC:
            setup_mpeg4_aac_codec_config(local_remote_seid_index); //  configuration.object_type = AVDTP_AAC_MPEG4_LC;
            break;
- A2DP/SRC/AS/BV-06-C: d, z 3, g, s, o, m
- A2DP/SRC/AS/BV-07-C: d, z 3, g, s, o, m
- A2DP/SRC/AS/BV-08-C: d, z 3, g, s, o, m


- A2DP/SRC/AS/BI-01-C: d, z 1, g, s, o, m


- A2DP/SRC/AVP/BI-10-C: 0
- A2DP/SRC/AVP/BI-11-C: 1
- A2DP/SRC/AVP/BI-12-C: 2
- A2DP/SRC/AVP/BI-13-C: B
- A2DP/SRC/AVP/BI-14-C: D
- A2DP/SRC/AVP/BI-16-C: e
- A2DP/SRC/AVP/BI-17-C: E
- A2DP/SRC/AVP/BI-18-C: F
- A2DP/SRC/AVP/BI-20-C: 3
- A2DP/SRC/AVP/BI-21-C: 4
- A2DP/SRC/AVP/BI-22-C: 5
- A2DP/SRC/AVP/BI-23-C: 6
- A2DP/SRC/AVP/BI-24-C: 7
- A2DP/SRC/AVP/BI-25-C: 8
- A2DP/SRC/AVP/BI-26-C: 9
- A2DP/SRC/AVP/BI-30-C: b
- A2DP/SRC/AVP/BI-31-C: G
- A2DP/SRC/AVP/BI-32-C: h
- A2DP/SRC/AVP/BI-33-C: H

- A2DP/SRC/CC/BV-09-I : (wait)
- A2DP/SRC/CC/BV-10-I : (wait)

- A2DP/SRC/REL/BV-01-I : g, s, o, m, S
- A2DP/SRC/REL/BV-02-I : g, s, o, m

- A2DP/SRC/SDP/BV-01 : (confirm)

- A2DP/SRC/SET/BV-01-I : g, s, o
- A2DP/SRC/SET/BV-02-I : (wait)
- A2DP/SRC/SET/BV-03-I : g, s, o, m
- A2DP/SRC/SET/BV-04-I : (wait)
- A2DP/SRC/SET/BV-05-I : (g, s, o, m, C, c) x 4
- A2DP/SRC/SET/BV-06-I : (C, (ok)) x 3

- A2DP/SRC/SUS/BV-01-I : g, s, o, m, P
- A2DP/SRC/SUS/BV-02-I : g, s, o, m

- IOPT/CL/A2DP-SRC/SFC/BV-01-I : 
    rm /tmp/btstack_*
    ./avdtp_source_test
    (yes), c
