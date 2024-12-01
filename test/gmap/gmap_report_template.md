# GMAP Test Report for TCLR 2024-2

DATE

## Facility & Member

BlueKitchen GmbH  
Engelstrasse 9  
8004 Zurich  
Switzerland

Name: Matthias Ringwald  
email: matthias@bluekitchen-gmbh.com  

Signature:


## Product

BlueKitchen Dual-Mode Bluetooth Stack  
Version: 1.6.2  

## Test Equipment
- MacBook Air M2 with macOS 15.0.1 used to run:
  - test automation
  - logic analyzer control
  - Host Subsystems for IUT and Lower Testers
- Controller Subsystem:
  - two instrumented nRF5340 Audio DKs 
  - one BL654/PTS dongle
  - All Controller Subsystems provide an HCI H4 interface over USB CDC.
  - Logic analyzer: Sales Logic 16 with 16 channels to measure time intervals 
     between events on the instrumented nRF5340 Audio DK
- Oscilloscope: Rigol DS1054Z for audio synchronization measurements


## Test Strategy

For the tests that are not available in PTS, different test setups have been used.

To access the SDU Synchronization Reference, the HCI firmware running on the NRF5340 Audio DK has been modified to 
toggle a GPIO at the time indicated by the timestamp in each received ISO packet.

Similarly, a GPIO is toggled at the time indicated by the result for the HCI LE Read ISO TX Sync command.
For the Peripheral to Central direction, the reported time corresponds to the SDU Synchronization Reference.

As shown in the following diagram, the test automation system controls up to three logical device "nodes" consisting
of a Host Subsystem (running on the laptop) and a connected Controller Subsystem. These nodes are assigned the roles
of IUT, Lower Tester 1, and Lower Tester 2 as needed. The HCI traces of the Host Subsystems can be processed as well.

The instrumented nRF5340 Audio DKs are connected to a logic analyzer which records a logic trace with 10 MSamples/s, 
resulting in a time resolution of 0.1 us seconds.

For the audio synchronization tests of a single device, a 1 kHz audio signal was sent from the Lower Tester and played
back over the MacBook Air M2 sound system and measured on a regular oscilloscope.

![Test Setuo](picts/test-setup.png)


## 4.2 - Low Latency Audio Streaming – Unicast
Test Cases are in PTS. 

IUT consists of Host Subsystem running on MacBook Air M2 connected to Bl654/PTS dongle over USB.

## 4.3 - Low Latency Audio Streaming – Broadcast
Test Cases are in PTS. 

IUT consists of Host Subsystem running on MacBook Air M2 connected to Bl654/PTS dongle over USB.

## 4.4.1.1 - Audio In to SDU Sync max latency, UGG to UGT – UGG

The Audio In to SDU Sync Latency equals the Audio Processing time plus the Transport Latency and must be
below 30 ms in this test group.

The LC3 encoding time for 10 seconds of audio at 48_6 on the MacBook Air M2 using Google's LC3 implementation
is only 100 ms. This results in a maximal encoding time of a a single 10 ms ISO frame for 2 channels of 0.2 ms. 
We therefore conclude that the Audio Processing time for the given audio configurations of this test group on 
this systems safely stays below 10 ms.  

With an Audio Processing time of 10 ms, the Transport Latency needs to be lower than 20 ms.

We measure the Transport Latency by capturing the time indicated by the HCI LE Read ISO TX Sync command
of the outgoing packet in the UGG as well as the SDU Synchronization Reference of the received 
packet on the UGG via the logic analyzer.

| Test Case | Transport Latency (us) | Min Latency (us) | Max Latency (us) |
|-----------|------------------------|------------------|------------------|
TEST_GROUP: 4.4.1.1
MEASUREMENTS: latency-min-max

## 4.4.1.2 - Audio In to SDU Sync max latency – BGS

The setup for this test group is identical to the previous one.

| Test Case | Transport Latency (us) | Min Latency (us) | Max Latency (us) |
|-----------|------------------------|------------------|------------------|
TEST_GROUP: 4.4.1.2
MEASUREMENTS: latency-min-max

## 4.4.2.1 - SDU Sync to Audio Out max latency – UGT

In this test group, we measure the Presentation Time by capturing the SDU Synchronization Reference 
of the received packet and signal the start of the Audio Out on the UGT via the logic analyzer.

| Test Case | Presentation Time (us) | Min Time (us) | Max. Time (us) |
|-----------|------------------------|---------------|----------------|
TEST_GROUP: 4.4.2.1
MEASUREMENTS: latency-min-max

## 4.4.2.2 - SDU Sync to Audio Out max latency – BGR

The setup for this test group is identical to the previous one.

| Test Case | Presentation Time (us) | Min Time (us) | Max. Time (us) |
|-----------|------------------------|---------------|----------------|
TEST_GROUP: 4.4.2.2
MEASUREMENTS: latency-min-max

## 4.4.3.1 - Audio In to SDU Sync max latency, UGT to UGG – UGT

In this test group, we measure the latency between Audio In and the SDU
Synchronization Reference with the logic analyzer. In this direction, the
SDU Synchronization Reference is available on the UGT as the result to the 
HCI LE Read ISO TX Sync command.

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.3.1
MEASUREMENTS: latency-jitter

## 4.4.3.2 - SDU Sync to Audio Out max latency, UGT to UGG – UGG

In this test group, we measure the SDU Sync to Audio Out Time by capturing the SDU Synchronization Reference 
of the received packet and signal the start of the Audio Out on the UGG via the logic analyzer.

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.3.2
MEASUREMENTS: latency-jitter

## 4.4.4 - UGG Max Total Latency in both directions

In this test group, process the HCI traces to measure the time between an ISO packet
sent by the Lower Tester / UGT and reception of the same ISO packet on the same or
the other Lower Tester / UGT. Similar to 4.4.1.1, we assume a Audio Processing
resp. Presentation Time of 10 ms. With the provided 70 ms budget, the measured 
latency needs to stay below 50 ms.


| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.4
MEASUREMENTS: latency-min-max

## 4.5.1 - Audio output synchronization between two UGT devices

In this test group, we measure the synchronization latency by capturing the 
SDU Synchronization Reference of both UGTs via the logic analyzer.

| Test Case | Synchronization Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.5.1
MEASUREMENTS: latency-min-max

## 4.5.2 - Audio output synchronization between two BGR devices

In this test group, we measure the synchronization latency by capturing the 
SDU Synchronization Reference of both BGRs via the logic analyzer.

| Test Case | Synchronization Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------------|------------------|-----------------|
TEST_GROUP: 4.5.2
MEASUREMENTS: latency-min-max

## 4.5.3 - Audio output synchronization between two Audio Outs from a single UGT

In this test group, we measure the synchronization latency of the two channels
of the audio output of the MacBook Air M2 with an oscilloscope.

TEST_GROUP: 4.5.3
MEASUREMENTS: *.png

## 4.5.4 - Audio output synchronization between two Audio Outs from a single BGR

In this test group, we measure the synchronization latency of the two channels
of the audio output of the MacBook Air wM2 ith an oscilloscope.

TEST_GROUP: 4.5.4
MEASUREMENTS: *.png
