#!/usr/bin/env python3

NUM_DEVICES = 3
MAX_DELTA_OFFSET = 0.0001
MAX_LATENCY_OFFSET = 0.0001

def get_toggles(folder_path):
    devices = []

    for i in range(NUM_DEVICES):
        new_dict = {'toggles' : [], 'deltas': []}
        devices.append(new_dict)

    # Get raw toggles
    with open(folder_path + "/digital.csv",'r') as digital:
        for line_number, line in enumerate(digital):
            # skip header
            if line_number == 0:
                continue
            fields = line.split(',')
            time = float(fields[0])
            for i in range(NUM_DEVICES):
                if (1 + i*3) < len(fields):
                    field = fields[1 + i*3]
                    new_state = int(field)
                    if line_number == 1:
                        devices[i]['current_state'] = new_state
                    else:
                        old_state = devices[i]['current_state']
                        if new_state != old_state:
                            devices[i]['toggles'].append(time)
                            devices[i]['current_state'] = new_state

    # Get text
    with open(folder_path + '/uart.csv') as uart:
        for line_number, line in enumerate(uart):
            # skip header
            if line_number == 0:
                continue
            fields = line.split(',')
            # get device id
            analyzer_name = fields[0].replace('"','')
            device_id = ['UART 0', 'UART 1','UART 2'].index(analyzer_name)
            # get character
            c = fields[4][1]
            if c == '!':
                # handle time complete
                delta_time    = devices[device_id]['text_time']
                delta_type    = devices[device_id]['text_type']
                delta_value   = devices[device_id]['text_value']
                delta_counter = devices[device_id]['text']
                devices[device_id]['deltas'].append((delta_time, delta_value, delta_type, delta_counter))
                pass
            elif c == '@':
                devices[device_id]['text_value'] = int(devices[device_id]['text']) / 1000000.0
                devices[device_id]['text'] = ''
            elif c in 'RT':
                # start of timestamp
                devices[device_id]['text_time'] = float(fields[2])
                devices[device_id]['text_type'] = c
                devices[device_id]['text'] = ''
            elif c in 'B':
                # start of timestamp
                delta_time = float(fields[2])
                delta_type = c
                delta_value = 0
                delta_counter = ''
                devices[device_id]['deltas'].append((delta_time, delta_value, delta_type, delta_counter))
            else:
                # append character
                devices[device_id]['text'] += c

        # Merge toggles with texts
        for i in range(NUM_DEVICES):
            events_r = []
            events_t = []
            events_b = []
            for toggle in devices[i]['toggles']:
                # find delta for it
                for (delta_time, delta_value, delta_type, delta_counter) in devices[i]['deltas']:
                    if abs(delta_time - toggle) < MAX_DELTA_OFFSET:
                        # found it
                        event_time = toggle - delta_value
                        if delta_type == 'R':
                            events_r.append((event_time, delta_counter))
                        elif delta_type == 'T':
                            events_t.append((event_time, delta_counter))
                        else:
                            events_b.append((event_time, delta_counter))

            devices[i]['events_r'] = events_r
            devices[i]['events_t'] = events_t
            devices[i]['events_b'] = events_b

    return devices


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


def true_wireless(folder_path):

    devices = get_toggles(folder_path)

    # match sdu sync references
    offsets_us = []
    for (sdu_sync_reference_a, _) in devices[0]['events_r']:
        # find matching ref
        for (sdu_sync_reference_b, _) in devices[1]['events_r']:
            delta = sdu_sync_reference_a - sdu_sync_reference_b
            if abs(delta) < MAX_LATENCY_OFFSET:
                delta_us = int(delta * 1000000)
                if abs(delta_us) > 10:
                    print(f"{sdu_sync_reference_a} {sdu_sync_reference_b} -> { delta_us }")
                offsets_us.append(delta_us)

    return calculate_average(offsets_us)


def audio_in_to_sdu_sync(tx_packets, rx_packets):

    # for i in range(20):
    #     print(tx_packets[i], rx_packets[i])

    transport_latencies_us = []
    for tx_time, tx_counter in tx_packets:
        for (rx_time, rx_counter) in rx_packets:
            if tx_counter == rx_counter and tx_time < rx_time:
                transport_latency = rx_time - tx_time
                if transport_latency < 1.0:
                    transport_latency_us = int(transport_latency * 1000000)
                    # ignore outliers
                    if transport_latency_us < 7000:
                        transport_latencies_us.append(transport_latency_us)
                break

    return calculate_average(transport_latencies_us)


def audio_in_to_sdu_sync_ugt_to_ugg(folder_path):

    devices = get_toggles(folder_path)

    # get outgoing packets
    tx_packets = devices[0]['events_t'][10:]
    rx_packets = devices[1]['events_r']

    return audio_in_to_sdu_sync(tx_packets, rx_packets)


def audio_in_to_sdu_sync_ugg_to_ugt(folder_path):

    devices = get_toggles(folder_path)

    # get outgoing packets
    tx_packets = devices[1]['events_t'][10:]
    rx_packets = devices[0]['events_r']

    return audio_in_to_sdu_sync(tx_packets, rx_packets)

def tx_packet_to_sdu_sync(folder_path):

    devices = get_toggles(folder_path)

    # get outgoing packets
    tx_packets = devices[0]['events_b'][20:]
    rx_packets = devices[1]['events_r']

    transport_latencies_us = []
    for tx_time, _ in tx_packets:
        for (rx_time, rx_counter) in rx_packets:
            if tx_time < rx_time:
                transport_latency = rx_time - tx_time
                if transport_latency < 1.0:
                    transport_latency_us = int(transport_latency * 1000000)
                    # ignore outliers
                    if transport_latency_us < 100000:
                        transport_latencies_us.append(transport_latency_us)
                    break

    return calculate_average(transport_latencies_us)


def sdu_sync_ref_to_audio_out(folder_path):
    devices = []
    sdu_sync_ref_to_audio_out_latencies_us = []

    for i in range(NUM_DEVICES):
        new_dict = {}
        devices.append(new_dict)

    # Get raw toggles
    with open(folder_path + "/digital.csv",'r') as digital:
        for line_number, line in enumerate(digital):
            # skip header
            if line_number == 0:
                continue
            fields = line.split(',')
            time = float(fields[0])
            for i in range(NUM_DEVICES):
                if (3 + i*3) < len(fields):
                    field = fields[3 + i*3]
                    new_state = int(field)
                    if line_number == 1:
                        devices[i]['current_state'] = new_state
                    else:
                        old_state = devices[i]['current_state']
                        if old_state == 0 and new_state == 1:
                            devices[i]['raise_us'] = time
                        if old_state == 1 and new_state == 0:
                            pulse_us = int((time - devices[i]['raise_us']) * 1000000)
                            sdu_sync_ref_to_audio_out_latencies_us.append(pulse_us)
                        devices[i]['current_state'] = new_state

    return calculate_average(sdu_sync_ref_to_audio_out_latencies_us)

if __name__ == "__main__":
    folder_path = '4.4.1.2/GMAP_BGS_MXLT_BV-05-C'
    result = tx_packet_to_sdu_sync(folder_path)
    print(result)