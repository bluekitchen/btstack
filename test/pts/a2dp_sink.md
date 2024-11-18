## Tool: avdtp_sink_test

- A2DP/SNK/AS/BV-01-C: (wait)
- A2DP/SNK/AS/BV-03-C: (wait)
- A2DP/SNK/AS/BV-04-C: (wait)
- A2DP/SNK/AS/BV-05-C: (wait)
- A2DP/SNK/AS/BV-06-C: (wait)
- A2DP/SNK/AS/BV-07-C: (wait)
- A2DP/SNK/AS/BV-08-C: (wait)
- A2DP/SNK/AS/BV-09-C: (wait)
- A2DP/SNK/AS/BV-10-C: (wait)
- A2DP/SNK/AS/BV-11-C: (wait)
- A2DP/SNK/AS/BV-12-C: (wait)
- A2DP/SNK/AS/BV-13-C: (wait)
- A2DP/SNK/AS/BV-14-C: (wait)

- A2DP/SNK/AVP/BI-01-C: Z
- A2DP/SNK/AVP/BI-02-C: Y
- A2DP/SNK/AVP/BI-03-C: 0
- A2DP/SNK/AVP/BI-04-C: X
- A2DP/SNK/AVP/BI-05-C: z
- A2DP/SNK/AVP/BI-06-C: y
- A2DP/SNK/AVP/BI-08-C: 1
- A2DP/SNK/AVP/BI-10-C: 2
- A2DP/SNK/AVP/BI-11-C: 3
- A2DP/SNK/AVP/BI-12-C: 4
- A2DP/SNK/AVP/BI-13-C: 5
- A2DP/SNK/AVP/BI-14-C: 6
- A2DP/SNK/AVP/BI-15-C: 7
- A2DP/SNK/AVP/BI-16-C: 8
- A2DP/SNK/AVP/BI-20-C: 9

- A2DP/SNK/CC/BV-01-I: (confirm)
- A2DP/SNK/CC/BV-02-I: (confirm)
- A2DP/SNK/CC/BV-03-I: (confirm)
- A2DP/SNK/CC/BV-04-I: (confirm)
- A2DP/SNK/CC/BV-05-I: (confirm)
- A2DP/SNK/CC/BV-06-I: (confirm)
- A2DP/SNK/CC/BV-07-I: (confirm)
- A2DP/SNK/CC/BV-08-I: (confirm)

- A2DP/SNK/REL/BV-01-I: (wait)
- A2DP/SNK/REL/BV-02-I: S

- A2DP/SNK/SDP/BV-02-I: (confirm)

- A2DP/SNK/SET/BV-01-I: (wait)
- A2DP/SNK/SET/BV-02-I: g, s, o
- A2DP/SNK/SET/BV-03-I: (wait)
- A2DP/SNK/SET/BV-04-I: g, s, o, m
- A2DP/SNK/SET/BV-05-I: (C, (OK)) x 3
- A2DP/SNK/SET/BV-06-I: (g, s, o, m, C, c) x 3

- A2DP/SNK/SUS/BV-01-I: (wait)
- A2DP/SNK/SUS/BV-02-I: P

- A2DP/SNK/SYN/BV-01-I: (D, (confirm)) x 4

- IOPT/CL/A2DP-SNK/SFC/BV-02-I : 
    rm /tmp/btstack_*
    ./avdtp_sink_test
    (yes), c
