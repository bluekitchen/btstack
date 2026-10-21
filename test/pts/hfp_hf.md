Tool: hfp_hf_test

- HFP/HF/SGSIT/SERR/BV-01-C:
- HFP/HF/SGSIT/ATTR/BV-01-C:
- HFP/HF/SGSIT/ATTR/BV-04-C:
- HFP/HF/SGSIT/ATTR/BV-05-C:
- HFP/HF/SGSIT/OFFS/BV-01-C:

- HFP/HF/CGSIT/SFC/BV-01-C: delete link keys, a
- 

HFP/HF/OOR/BV-01-C: f, B, A, (wait 55sec)
HFP/HF/OOR/BV-02-C: f, B, A, (wait 55sec), a, b

HFP/HF/TRS/BV-01-C: f

HFP/HF/PSI/BV-01-C: (confirm)
HFP/HF/PSI/BV-02-C: (confirm)
HFP/HF/PSI/BV-03-C: (confirm)
HFP/HF/PSI/BV-04-C: g, (confirm)

HFP/HF/ACS/BV-01-C: b 
HFP/HF/ACS/BV-03-C: (wait)
HFP/HF/ACS/BV-05-C: b
HFP/HF/ACS/BV-07-C: f
HFP/HF/ACS/BV-09-C: b
HFP/HF/ACS/BV-12-C: f
HFP/HF/ACS/BI-13-C: f (Secure Connections not enabled, BTstack will reject connection when Link Key with SC available)
HFP/HF/ACS/BV-15-C: (confirm)
? HFP/HF/ACS/BV-17-C: b (requires Controller with Secure Connection)

HFP/HF/ACR/BV-01-C: f, B
HFP/HF/ACR/BV-02-C: f

HFP/HF/CLI/BV-01-C: L, f

HFP/HF/ICA/BV-01-C: f
HFP/HF/ICA/BV-02-C: f, F, f
HFP/HF/ICA/BV-03-C: o, f (ok if you see RING message)
HFP/HF/ICA/BV-04-C: f
HFP/HF/ICA/BV-05-C: f
HFP/HF/ICA/BV-06-C: (confirm)
HFP/HF/ICA/BV-17-C: a, f

HFP/HF/ICR/BV-01-C: G
HFP/HF/ICR/BV-02-C: (confirm)

HFP/HF/TCA/BV-01-C: f, F
HFP/HF/TCA/BV-02-C: f
HFP/HF/TCA/BV-03-C: f
HFP/HF/TCA/BV-04-C: i, F

HFP/HF/TDS/BV-01-C: (wait)

HFP/HF/TDS/BV-01-C: b, (confirm)

HFP/HF/ATH/BV-03-C: a
HFP/HF/ATH/BV-04-C: f
HFP/HF/ATH/BV-05-C: (confirm)
HFP/HF/ATH/BV-06-C: f
HFP/HF/ATH/BV-09-C: (confirm) (the test is about HF power off/one)

HFP/HF/ATA/BV-01-C: f
HFP/HF/ATA/BV-02-C: f, A
HFP/HF/ATA/BV-03-C: f

HFP/HF/OCN/BV-01-C: i

HFP/HF/OCM/BV-01-C: j
HFP/HF/OCM/BV-02-C: J

HFP/HF/OCL/BV-01-C: W
HFP/HF/OCL/BV-02-C: W

HFP/HF/TWC/BV-01-C: f, u
HFP/HF/TWC/BV-02-C: f, U
HFP/HF/TWC/BV-03-C: f, v, v, U
HFP/HF/TWC/BV-04-C: f, v, V
HFP/HF/TWC/BV-05-C: f, W     // U, I, U, j, U
HFP/HF/TWC/BV-06-C: f, v, w

HFP/HF/CIT/BV-01-C: (wait)

HFP/HF/ENO/BV-01-C: m, f

HFP/HF/VRA/BV-01-C: N, n    
HFP/HF/VRA/BV-02-C: (confirm)
HFP/HF/VRA/BV-03-C: N, n

HFP/HF/VRD/BV-01-C: N, n

HFP/HF/VTG/BV-01-C: x

HFP/HF/TDC/BV-01-C: f, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, *, #

HFP/HF/RSV/BV-01-C: f, o
HFP/HF/RSV/BV-02-C: f
HFP/HF/RSV/BV-03-C: f, f

HFP/HF/RMV/BV-01-C: f, q
HFP/HF/RMV/BV-02-C: f, 
HFP/HF/RMV/BV-03-C: f, f

HFP/HF/ECS/BV-01-C: X (PTS does not send phone number via CLCC, 1st on hold, 2nd active)
HFP/HF/ECS/BV-02-C: a, X (PTS does not send phone number via CLCC, 1st on hold, 2nd active)
HFP/HF/ECS/BV-03-C: f, X 

HFP/HF/ECC/BV-01-C: f, v, y
HFP/HF/ECC/BV-02-C: f, v, Y, U

HFP/HF/RHH/BV-01-C: [. X
HFP/HF/RHH/BV-02-C: ], X
HFP/HF/RHH/BV-03-C: X
HFP/HF/RHH/BV-04-C: {, X
HFP/HF/RHH/BV-05-C: X, X
HFP/HF/RHH/BV-06-C: X, }, X
HFP/HF/RHH/BV-07-C: X, X
HFP/HF/RHH/BV-08-C: X, X 

HFP/HF/NUM/BV-01-C: ? (use the `?` command to query caller subscriber number)
HFP/HF/NUM/BI-01-C: ? (use the `?` command to query caller subscriber number)

HFP/HF/SLC/BI-01-C: a
HFP/HF/SLC/BV-01-C: a
HFP/HF/SLC/BV-02-C: (wait)
HFP/HF/SLC/BV-04-C: (wait)
HFP/HF/SLC/BV-05-C: a
HFP/HF/SLC/BV-06-C: (wait)
HFP/HF/SLC/BV-08-C: a
HFP/HF/SLC/BV-09-C: a
HFP/HF/SLC/BV-10-C: a
choice:
- HFP/HF/SLC/BV-03-C: a 
or
- HFP/HF/SLC/BV-11-C: a

HFP/HF/ACC/BV-03-C: b
HFP/HF/ACC/BV-05-C: (wait)
HFP/HF/ACC/BV-06-C: (wait)
HFP/HF/ACC/BV-07-C: (wait)
HFP/HF/ACC/BV-08-C: b
HFP/HF/ACC/BV-09-C: b
HFP/HF/ACC/BV-10-C: b
HFP/HF/ACC/BV-11-C: b
HFP/HF/ACC/BV-12-C: (wait)
HFP/HF/ACC/BV-13-C: (wait)
HFP/HF/ACC/BV-14-C: f, b
HFP/HF/ACC/BV-15-C: b
HFP/HF/ACC/BV-16-C: f, b
HFP/HF/ACC/BV-17-C: (wait)
HFP/HF/ACC/BV-18-C: (wait)

HFP/HF/WBS/BV-02-C: (wait)
HFP/HF/WBS/BV-03-C: (wait)
- HFP/HF/WBS/BV-04-C: (wait)

HFP/HF/SWB/BV-01-C: (wait)
HFP/HF/SWB/BV-02-C: (wait)

HFP/HF/DIS/BV-01-C: =, (wait)
HFP/HF/DIS/BV-02-C: =, (wait)

HFP/HF/SDP/BV-02-C: (wait)
HFP/HF/SDP/BV-03-C: =, (wait), t, a

HFP/HF/IIA/BV-04-C: D

HFP/HF/HFI/BV-01-C: !, !
- HFP/HF/HFI/BI-01-C:

HFP/HF/VRR/BV-01-C: R, r

HFP/HF/VTA/BV-01-C: R, R

HFP/HF/ATAH/BV-01-C: f, b, B

HFP/HF/OCA/BV-01-C: (wait)

IOPT/HFP/HF/CGSIT/SFC/BV-01-C: =, a
IOPT/HFP/HF/SDPR/BV-01-C: (wait)