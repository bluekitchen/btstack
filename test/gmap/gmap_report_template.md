# GMAP Test Report

## Tester Info

Matthias Ringwald  
BlueKitchen GmbH  
Engelstrasse 9  
8004 Zurich  
matthias@bluekitchen-gmbh.com  

## Test Equipment
- MacBook Air M2 with macOS 15.0.1 used to run:
  - test automation
  - logic analyzer control
  - all Host Subsystems 
- Controller Subsystems:
  - two instrumented nRF5340 Audio DKs 
  - one BL654/PTS dongle
  - All Controller Subsystems provides an HCI H4 interface over USB CDC.
- Logic analyzer Sales Logic 16 with 16 channels to measure time intervals between events
- Oscilloscope Rigol for audio synchronization measurements


## Test Strategy
For tests that are not available in PTS, different test setups have been used.

To access the SDU Synchronization Reference, the HCI firmware running on the NRF5340 Audio DK has been modified to 
toggle a GPIO at the time indicated by the timestamp in each received ISO packet.

Similarly, another GPIO was toggled at the time indicated by the result for the HCI LE Read ISO TX Sync command.
For the Peripheral to Central direction, the reported time corresponds to the SDU Synchronization Reference.

As shown in the following diagram, the test automation system controls up to three logical device nodes consisting
of a Host Subsystem (running on the laptop) and a connected Controller Subsystem. These nodes are assigned the roles
of IUT, Lower Tester 1, and Lower Tester 2 as needed. The HCI traces of the Host Subsystems can be processed as well.

The instrumented nRF5340 Audio DKs are connected to a logic analyzer which records a logic trace with 10 MSamples/s. 

For the audio synchronization tests of a single device, a 1 kHz audio signal was sent from the Lower Tester and played
back over the laptop sound system and measured on a regular oscilloscope.

![Test Setuo](picts/test-setup.png)


## 4.2 - Low Latency Audio Streaming – Unicast
Test Cases are in PTS. 

IUT consists of Host Subsystem running on MacBook Air M2 connected to Bl654/PTS dongle over USB.

## 4.3 - Low Latency Audio Streaming – Broadcast
Test Cases are in PTS. 

IUT consists of Host Subsystem running on MacBook Air M2 connected to Bl654/PTS dongle over USB.

## 4.4.1.1 - Audio In to SDU Sync max latency, UGG to UGT – UGG

In this setup, we capture both the HCI LE Read ISO TX Sync of the outgoing packet in the UGG as well as 
the SDU Synchronization Reference of the received packet on the UGG via the logic analyzer.
This interval corresponds to the effective Transport Latency.
The Audio In to Sync Latency is equal to the Audio Processing time plus the Transport Latency.
The audio processing on our Host Subsystem for the highest audio quality, 48_6, is less than 2 ms.
We therefore conclude that the Audio Processing time on this systems is safely below 10 ms.
With an Audio Processing time of 10 ms, the Transport Latency needs to be below 20 ms.

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.1.1
MEASUREMENTS: config.txt

## 4.4.1.2 - Audio In to SDU Sync max latency – BGS

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.1.2
MEASUREMENTS: config.txt

## 4.4.2.1 - SDU Sync to Audio Out max latency – UGT

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.2.1
MEASUREMENTS: config.txt

## 4.4.2.2 - SDU Sync to Audio Out max latency – BGR

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.2.2
MEASUREMENTS: config.txt

## 4.4.3.1 - Audio In to SDU Sync max latency, UGT to UGG – UGT

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.3.1
MEASUREMENTS: config.txt

## 4.4.3.2 - SDU Sync to Audio Out max latency, UGT to UGG – UGG

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.3.2
MEASUREMENTS: config.txt

## 4.4.4 - UGG Max Total Latency in both directions

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.4.4
MEASUREMENTS: config.txt

## 4.5.1 - Audio output synchronization between two UGT devices

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.5.1
MEASUREMENTS: config.txt

## 4.5.2 - Audio output synchronization between two BGR devices

| Test Case | Transport Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|------------------------|------------------|-----------------|
TEST_GROUP: 4.5.2
MEASUREMENTS: config.txt

## 4.5.3 - Audio output synchronization between two Audio Outs from a single UGT

TEST_GROUP: 4.5.3
MEASUREMENTS: *.png

## 4.5.4 - Audio output synchronization between two Audio Outs from a single BGR

TEST_GROUP: 4.5.4
MEASUREMENTS: *.png
