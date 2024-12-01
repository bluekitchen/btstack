
# GMAP Testing notes

## Bridge Info
- tx_queue: HCI packets received from UART and sent to Controller
- rx_queue: HCI packets received from Controller and sent over UART
- uart_tx_queue:

## Hardware Info

### nRF5340 Audio DK
- J-Link OB provides two virtual COM ports
- P1.05 UART1_TXD  - N/A - Zephyr UART 0
- P1.09 UART2_TXD  - D0  - Zephyr UART 1
- P1.01 Timesync   - D10 

## nRF5340 Application
- le_audio_rx.c: le_audio_rx_data_handler(). uses audio_sync_timer_capture to get current time
- delta about 36.680 ms, on every start, most packets +/- 1 us

## Audio Sync Timer
Uses hardware events to capture high speed (1 Mhz) and low speed (32786 Hz) counters at the same time.
During evaluation, latency between left and right has been around +/- 2 us, but sometimes was +/- 30 us.
Using a critical section around "get time & toggle" helps a bit, but error is still there.
Theory: overflow isn't 100% correct. 
Fix: read timer twice and discard if negative or delta > 10 us.
TODO: verify timer read, e.g. measure 100 times, then report anomalies

## Build - HCI over USB CDC

### No RTT
`west build -b nrf5340_audio_dk_nrf5340_cpuapp -- -DEXTRA_DTC_OVERLAY_FILE=usb.overlay -DOVERLAY_CONFIG=overlay-usb.conf`

### With RTT
`west build -b nrf5340_audio_dk_nrf5340_cpuapp -- -DEXTRA_DTC_OVERLAY_FILE=usb.overlay -DOVERLAY_CONFIG="overlay-usb.conf debug.conf"`

### With RTT and GMAP Measurement UART on P1.09 / Zephyr UART1 = Nordic UART 2
`west build -b nrf5340_audio_dk_nrf5340_cpuapp -- -DEXTRA_DTC_OVERLAY_FILE="usb.overlay gmap.overlay" -DOVERLAY_CONFIG="overlay-usb.conf debug.conf"`

## Flash with west

`west flash`

### Flash with Ozone

Open Ozone, new project:
- nrf5340xxx_APP, 
- /users/mringwal/projects/nordic/hci_uart_iso_timesync/build/zephyr/zephyr.elf

## ToDo
+ Toggle GPIO for each received ISO packet
+ Get RTT Output to work
+ Log timestamps for packet rx and toggle
	- each time series looks valid
	- toggle value may have 10 or more ms delay (which is expected on an RTOS)
	- delta is a few seconds, one time 4.2s another time 3.8s
+ Compile LE Audio Unicast Gateway 
+ Check delta between processing (recv_frame_ts) and sdu_ref 
+ Select UART for measurements
+ Test UART blocking write
+ Write SDU reference - GPIO Toggle to UART 
+ Process csv + uart captures
+ Verify audio sync time capture
+ Perform True-Wireless Latency Measurements
+ Automate test
+ Send HCI LE Read ISO TX Sync for each sent packet

## Ides
- Emit vendor event for each received ISO packet, which allows to calculate the SDU Sync Ref time w.r.t. HCI trace

## nRF5340 Application
- le_audio_rx.c: le_audio_rx_data_handler(). uses audio_sync_timer_capture to get current time
- delta about 36.6 ms on every start -> looks good

