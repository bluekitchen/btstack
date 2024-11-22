#!/usr/bin/env python3

NUM_DEVICES = 3
MAX_DELTA_OFFSET = 0.0001
MAX_LATENCY_OFFSET = 0.0001

def true_wireless(folder_path):
    result = {}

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
                if (1 + i*2) < len(fields):
                    field = fields[1 + i*2]
                    new_state = int(field)
                    if line_number == 1:
                        devices[i]['current_state'] = new_state
                    else:
                        old_state = devices[i]['current_state']
                        if new_state != old_state:
                            devices[i]['toggles'].append(time)
                            devices[i]['current_state'] = new_state

    # Get deltas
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
                # handle complete
                delta_time = devices[device_id]['text_time']
                delta_text = devices[device_id]['text']
                delta_value = int(delta_text[1:]) / 1000000.0
                devices[device_id]['deltas'].append((delta_time, delta_value))
                pass
            elif c in 'RT':
                # start of timestamp
                devices[device_id]['text_time'] = float(fields[2])
                devices[device_id]['text'] = c
            else:
                # append character
                devices[device_id]['text'] += c

    # Merge toggles with deltas
    for i in range(NUM_DEVICES):
        sdu_sync_references = []
        for toggle in devices[i]['toggles']:
            # find delta for it
            for (delta_time, delta_value) in devices[i]['deltas']:
                if abs(delta_time - toggle) < MAX_DELTA_OFFSET:
                    # found it
                    sdu_sync_reference = toggle - delta_value
                    sdu_sync_references.append(sdu_sync_reference)
        devices[i]['sdu_sync_refs'] = sdu_sync_references

    # match sdu sync references
    offsets_us = []
    for sdu_sync_reference_a in devices[0]['sdu_sync_refs']:
        # find matching ref
        for sdu_sync_reference_b in devices[1]['sdu_sync_refs']:
            delta = sdu_sync_reference_a - sdu_sync_reference_b
            if abs(delta) < MAX_LATENCY_OFFSET:
                delta_us = int(delta * 1000000)
                if abs(delta_us) > 10:
                    print(f"{sdu_sync_reference_a} {sdu_sync_reference_b} -> { delta_us }")
                offsets_us.append(delta_us)

    # get average offset
    latency_sum_us = 0
    for offset_us in offsets_us:
        latency_sum_us += offset_us
    latency_static_us = latency_sum_us / len(offsets_us)

    # get min/max
    jitter_min = 0
    jitter_max = 0
    for offset_us in offsets_us:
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

if __name__ == "__main__":
    folder_path = 'GMAP_UGT_SYNC_BV-16-C'
    result = true_wireless(folder_path)
    print(result)