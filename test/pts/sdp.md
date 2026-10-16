# SDP

tool: classic_test

SDP/SR/*: C, D
SDP/SR/SS/BV-03: C, D, S

tool: sdp_test

The tool is connectable and bondable by default. It registers the SPP Counter and
UUID128 Test SDP records used by `classic_test`.

- `a`: send a Service Search Attribute Request to the configured PTS address.
- `s`: send a Service Search Request; the first returned record is used by `r`.
- `r`: send a Service Attribute Request for that record.
- `S`: enable single-record SDP server responses for continuation testing.

SDP/CL/SA/BV-01: s, r
SDP/CL/SA/BV-02: a
