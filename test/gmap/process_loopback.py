#!/usr/bin/env python3
# BlueKitchen GmbH (c) 2014

# primitive dump for PacketLogger format

# APPLE PacketLogger
# typedef struct {
# 	uint32_t	len;
# 	uint32_t	ts_sec;
# 	uint32_t	ts_usec;
# 	uint8_t		type;   // 0xfc for note
# }

import sys
import datetime
import struct
from bisect import bisect

packet_types = [ "CMD =>", "EVT <=", "ACL =>", "ACL <=", "0x04", "0x05", "0x06", "0x07", "SCO =>", "SCO <=", "0x0A", "0x0B", "ISO =>", "ISO <="]

def read_header(f):
	bytes_read = f.read(13)
	if bytes_read:
		return struct.unpack(">IIIB", bytes_read)
	else:
		return (-1, 0, 0, 0)

def as_hex(data):
	str_list = []
	for byte in data:
	    str_list.append("{0:02x} ".format(byte))
	return ''.join(str_list)

sec_to_usec_conversion = 1000000.0

def get_packets_of_type(file_name, packet_type, data_offset):
	packets_time_us = []
	packets_data = []
	with open (file_name, 'rb') as fin:
		pos = 0
		try:
			while True:
				len, ts_sec, ts_usec, type = read_header(fin)
				if len < 0:
					break
				packet_len = len - 9;
				if (packet_len > 66000):
					print ("Error parsing pklg at offset %u (%x)." % (pos, pos))
					break
				packet  = fin.read(packet_len)
				pos     = pos + 4 + len
				time_us = ts_sec * sec_to_usec_conversion + ts_usec

				if type == packet_type:
					if packet_len > data_offset:
						packets_time_us.append(time_us)
						packets_data.append(packet[data_offset:])

		except TypeError:
			print ("Error parsing pklg at offset %u (%x)." % (pos, pos))

	return (packets_time_us, packets_data)

def get_iso_rx_packets(file_name):
	return get_packets_of_type(file_name, 0x0D, 12)

def get_iso_tx_packets(file_name):
	return get_packets_of_type(file_name, 0x0C, 8)


def find_iso_rx_packet(tx_timestamp_us, iso_tx_packet_data, iso_rx_packets_time_us, iso_rx_packets_data):
	max_data_len = 1

	iso_rx_packets_num     = len(iso_rx_packets_data)

	index = bisect(iso_rx_packets_time_us, tx_timestamp_us)
	if index == iso_rx_packets_num:
		index = index - 1
	if index > 0:
		index = index - 1

	# print("len %d, index %d, out ts %d" % (iso_rx_packets_num, index, iso_tx_packet_time_us))
	iso_rx_packet_time_us = iso_rx_packets_time_us[index]
	# print("len RX %d, index %d" % (iso_rx_packets_num, index))
	
	for i in range(index, len(iso_rx_packets_data)):
		delta_time = iso_rx_packets_time_us[i] - tx_timestamp_us

		if delta_time > 200000:
			return None

		if iso_rx_packets_data[i][0] == iso_tx_packet_data[0]:
			return i 

	return None

def looback_analyse(tx_file, rx_file):

	# tuple of two lists ([time_us], [data])

	iso_tx_packets_time_us, iso_tx_packets_data = get_iso_tx_packets(tx_file)
	iso_rx_packets_time_us, iso_rx_packets_data = get_iso_rx_packets(rx_file)
	iso_tx_packets_num = len(iso_tx_packets_time_us)
	iso_rx_packets_num = len(iso_rx_packets_time_us)

	print(f"Loaded {iso_tx_packets_num} ISO TX packets from {tx_file}")
	print(f"Loaded {iso_rx_packets_num} ISO RX packets from {rx_file}")

	transmit_latencies_us = []

	for i in range(iso_tx_packets_num):
		iso_tx_packet_time_us = iso_tx_packets_time_us[i]
		iso_tx_packet_data    = iso_tx_packets_data[i]

		rx_index = find_iso_rx_packet(iso_tx_packet_time_us, iso_tx_packet_data, iso_rx_packets_time_us, iso_rx_packets_data)

		if rx_index is not None:
			transmit_latencies_us.append(iso_rx_packets_time_us[rx_index]- iso_tx_packet_time_us)
		# else:
		# 	print("ISO OUT packet with timestamp greater or equal then %d not found" % iso_tx_packet_time_us)

	return transmit_latencies_us


def calculate_average(latencies_us):
    result = {}

    # get average offset
    latency_sum_us = 0
    for latency_us in latencies_us:
        latency_sum_us += latency_us
    latency_static_us = latency_sum_us / len(latencies_us)

    # get min/max
    jitter_min = 0
    jitter_max = 0
    for offset_us in latencies_us:
        jitter = offset_us - latency_static_us
        if jitter < jitter_min:
            jitter_min = jitter
        if jitter > jitter_max:
            jitter_max = jitter

    print(f"Static latency {latency_static_us} us")
    print(f"Jitter min {jitter_min} us / jitter max { jitter_max } us")

    result['static_latency_us'] = latency_static_us
    result['dynamic_latency_min_us'] = jitter_min
    result['dynamic_latency_max_us'] = jitter_max

    return result

def process_loopback(tx_file, rx_file):
	latencies_us = looback_analyse(tx_file, rx_file)
	return calculate_average(latencies_us)

if __name__ == "__main__":
	folder_path = '4.4.4/GMAP_UGG_MXLT_BV-272-C'
	print(process_loopback(folder_path + '/UGT0.pklg', folder_path+'/UGT0.pklg'))
