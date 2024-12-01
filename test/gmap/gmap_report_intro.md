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
