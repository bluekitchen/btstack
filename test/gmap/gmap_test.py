#!/usr/bin/env python3
#
# Perform GMAP Test Cases
#
# Copyright 2024 BlueKitchen GmbH
#

import os
import subprocess
import sys
import select
import shutil
import datetime
import time

import gmap_test_cases

from process import true_wireless, sdu_sync_ref_to_audio_out, audio_in_to_sdu_sync_ugg_to_ugt, \
    audio_in_to_sdu_sync_ugt_to_ugg, tx_packet_to_sdu_sync
from process_loopback import process_loopback

from saleae import automation


# tester config
debug      = True
regenerate = False

BUILD_FOLDER = '../../port/posix-h4/build'

# 1 IUT + 1-2 LTs: iut, lt1, lt2
usb_devs_regular =      ['/dev/tty.usbmodemC4449C7C2A391']
usb_devs_instrumented = ['/dev/tty.usbmodem111401', '/dev/tty.usbmodem112401']

audio_config_to_ugt = {
    'ac1'    : { 'UGT0': 'b', },
    'ac2'    : { 'UGT0': 'b', },
    'ac3'    : { 'UGT0': 'b', },
    'ac4'    : { 'UGT0': 'a', },
    'ac5'    : { 'UGT0': 'a', },
    'ac6i'   : { 'UGT0': 'b', },
    'ac6ii'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac7ii'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac8i'   : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac8ii'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac11i'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac11ii' : { 'UGT0': 'c', 'UGT1': 'd' },
}

audio_configurations = {
    # (num lower testers, device type mapping)
    'ac1':   (1),
    'ac3':   (1),
    'ac2':   (1),
    'ac4':   (1),
    'ac5':   (1),
    'ac6i':  (1),
    'ac6ii': (2),
    'ac7ii': (2),
    'ac8i':  (1),
    'ac8ii': (2),
    'ac11i': (1),
    'ac11ii':(2),
    'ac12':  (1),
    'ac13':  (2),
    'ac14':  (1),
}

audio_config_to_loopback_files = {
    # TX -> RX
    'ac3'    : ('UGT0', 'UGG'),
    'ac5'    : ('UGT0', 'UGG'),
    'ac7ii'  : ('UGT0', 'UGT1'),
    'ac8i'   : ('UGT0', 'UGG'),
    'ac8ii'  : ('UGT0', 'UGT0'),
    'ac11i'  : ('UGT0', 'UGG'),
    'ac11ii' : ('UGT1', 'UGT0'),
}

testcase_groups = {
    '4.4.1.1': {
        'logic_analyzer': 'audio-in-to-sdu-sync-ugg-to-ugt',
        'device_types': { 'UGG' : 'instrumented', 'UGT0' : 'instrumented', 'UGT1' : 'regular'},
    },
    '4.4.1.2': {
        'logic_analyzer': 'tx-packet-to-sdu-sync',
        'device_types': { 'BGS' : 'instrumented', 'BGR0' : 'instrumented', 'BGR1' : 'regular'},
        'iut_mode': 'loopback',
    },
    '4.4.2.1' : {
        'device_types': {'UGG': 'instrumented', 'UGT0': 'instrumented' },
        'logic_analyzer': 'sdu-sync-ref-to-audio-out',
    },
    '4.4.2.2' : {
        'device_types': {'BGS': 'instrumented', 'BGR0': 'instrumented', 'BGR1': 'regular' },
        'logic_analyzer': 'sdu-sync-ref-to-audio-out',
    },
    '4.4.3.1' : {
        'logic_analyzer': 'audio-in-to-sdu-sync-ugt-to-ugg',
        'device_types': {'UGG': 'instrumented', 'UGT0': 'instrumented', 'UGT1': 'regular'},
    },
    '4.4.3.2' : {
        'device_types': {'UGG': 'instrumented', 'UGT0': 'instrumented', 'UGT1': 'regular' },
        'logic_analyzer': 'sdu-sync-ref-to-audio-out',
    },
    '4.4.4' : {
        'device_types': {'UGG': 'instrumented', 'UGT0': 'instrumented', 'UGT1': 'regular'},
        'iut_mode' : 'loopback',
        'hci_process' : 'loopback',
    },
    '4.5.1' : {
        'logic_analyzer' : 'true-wireless',
        'device_types': {'UGG': 'regular', 'UGT0': 'instrumented', 'UGT1': 'instrumented'},
    },
    '4.5.2': {
        'logic_analyzer': 'true-wireless',
        'device_types': {'BGS': 'regular', 'BGR0': 'instrumented', 'BGR1': 'instrumented'},
    }
}


class Node:

    def __init__(self):
        self.prog = 'none'
        self.usb_dev = 'none'
        self.name = 'node'
        self._got_line = False
        self.peer_addr = None
        self.failure   = None
        self.packet_log = None

    def get_name(self):
        return self.name

    def set_name(self, name):
        self.name = name

    def set_prog(self, prog):
        self.prog = prog;

    def set_auth_req(self, auth_req):
        self.auth_req = auth_req

    def set_io_capabilities(self, io_capabilities):
        self.io_capabilities = io_capabilities

    def set_oob_data(self, oob_data):
        self.oob_data = oob_data

    def set_failure(self, failure):
        self.failure = failure

    def set_usb_dev(self, dev):
        self.usb_dev = dev

    def get_stdout_fd(self):
        return self.stdout.fileno()

    def read_stdout(self):
        c = os.read(self.stdout.fileno(), 1).decode("utf-8")
        if len(c) == 0:
            return
        if c in '\n\r':
            if len(self.linebuffer) > 0:
                self._got_line = True
        else:
            self.linebuffer += c

    def got_line(self):
        return self._got_line

    def fetch_line(self):
        line = self.linebuffer
        self.linebuffer = ''
        self._got_line = False
        return line

    def start_process(self, extra=[]):
        args = ["stdbuf", "-oL", self.prog, '-u', self.usb_dev, '-l', self.packet_log] + extra
        print('%s - "%s"' % (self.name, ' '.join(args)))
        self.p = subprocess.Popen(args, bufsize=0, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (self.stdin, self.stdout) = (self.p.stdin, self.p.stdout)
        self.linebuffer = ''

    def set_packet_log(self, path):
        self.packet_log = path

    def set_bd_addr(self, addr):
        self.bd_addr = addr

    def get_bd_addr(self):
        return self.bd_addr

    def set_peer_addr(self, addr):
        self.peer_addr = addr

    def write(self, string):
        print("CMD -> %s: %s" % (self.name, string))
        self.stdin.write(string.encode('utf8'))

    def terminate(self):
        self.write('x')
        # wait for 'EXIT' message indicating coverage data was written
        while not self.got_line():
            self.read_stdout()
        self.p.terminate()

    def wait_for_exit(self):
        self.p.wait(5)
#        while not self.p.poll() is None:
#            self.read_stdout()

def run(test_descriptor, nodes):
    nodes_ready = 0
    while True:
        # create map fd -> node
        nodes_by_fd = { node.get_stdout_fd():node for node in nodes }
        read_fds = nodes_by_fd.keys()
        (read_ready, write_ready, exception_ready) = select.select(read_fds,[],[])
        for fd in read_ready:
            node = nodes_by_fd[fd]
            node.read_stdout()
            if node.got_line():
                line = node.fetch_line()
                if debug:
                    print('%s: %s' % (node.get_name(), line))
                if 'LEAUDIO_SUBEVENT_CSIS_SERVER_RSI' in line:
                    audio_config = test_descriptor['ac']
                    ac_for_ugt = audio_config_to_ugt[ audio_config ]
                    node.write( ac_for_ugt[node.get_name()] )
                elif line.startswith( 'Start Advertising' ):
                    # up and running
                    nodes_ready += 1
                    if nodes_ready == test_descriptor['lt_count']:
                        iut = Node()
                        iut.set_prog('%s/le_audio_unicast_gateway' % BUILD_FOLDER)
                        iut.set_name('UGG')
                        iut.usb_dev = test_descriptor['devices'][iut.get_name()]
                        iut.set_packet_log(os.path.join(test_folder, iut.get_name() + '.pklg'))
                        extra_args = []
                        extra_args += [ '-m' ]
                        extra_args += [ '-o',  test_descriptor['iut_mode'] ]
                        extra_args += [ '--audio_config', test_descriptor['ac']]
                        speaker_set_name = test_descriptor['qos_ugg_to_ugt']
                        if speaker_set_name != "N/A":
                            extra_args += [ '--speaker_set_name', speaker_set_name]
                        microphone_set_name = test_descriptor['qos_ugt_to_ugg']
                        if microphone_set_name != "N/A":
                            extra_args += [ '--microphone_set_name', microphone_set_name]
                        iut.start_process(extra_args)
                        nodes.append(iut)
                elif line.startswith('Please select BIS channel if needed and start scanning'):
                    node.write( 's')
                    # up and running
                    nodes_ready += 1
                    if nodes_ready == test_descriptor['lt_count']:
                        iut = Node()
                        iut.set_prog('%s/le_audio_broadcast_source' % BUILD_FOLDER)
                        iut.set_name('BGS')
                        iut.usb_dev = test_descriptor['devices'][iut.get_name()]
                        iut.set_packet_log(os.path.join(test_folder, iut.get_name() + '.pklg'))
                        extra_args = []
                        extra_args += [ '-o',  test_descriptor['iut_mode'] ]
                        extra_args += [ '--audio_config', test_descriptor['ac']]
                        extra_args += [ '--qos_setting', test_descriptor['QoS Setting']]
                        iut.start_process(extra_args)
                        nodes.append(iut)
                elif line.startswith('Please select sample'):
                    node.write( 's' )
                elif line.startswith('EXIT'):
                    nodes_ready -= 1
                    print(f'Node {node.get_name()} stopped, still running: {nodes_ready}')
                    if nodes_ready < 0:
                        if 'latency_measurement' in test_descriptor:
                            print( test_descriptor['latency_measurement'] )
                        return
                elif line.startswith('average:'):
                    measurement = line.split(': ')[1]
                    average = measurement.split()[0]
                    #print( 'average: {}'.format( average ) )
                    test_descriptor['latency_measurement'] = line
                elif line.startswith('DISCONNECTED'):
                    # Abort on unexpected disconnect
                    print('%s unexpected disconnect' % node.get_name())
                    test_descriptor['error'] = 'DISCONNECTED'
                    return
                elif line.startswith('COUNTER'):
                    print('%s notification received' % node.get_name())
                    return;


def write_config(fout, test_descriptor):
    attributes = [
        'latency_measurement',
        'static_latency_us',
        'dynamic_latency_min_us',
        'dynamic_latency_max_us',
        'qos_ugg_to_ugt',
        'qos_ugt_to_ugg',
        'ac',
    ]

    # header
    fout.write('Test: %s\n' % test_descriptor['name'])
    fout.write('Date: %s\n' % str(datetime.datetime.now()))
    fout.write('\n')
    for key in attributes:
        if key in test_descriptor:
            value = test_descriptor[key]
            fout.write(f'{key}: {value}\n')


def run_with_logic_analyzer(test_descriptor, nodes):
    with automation.Manager.connect(port=10430) as manager:
        # configure channels and samplerate
        device_configuration = automation.LogicDeviceConfiguration(
            enabled_digital_channels=[0, 1, 2, 3, 4, 5],
            digital_sample_rate=10_000_000,
        )
        # Select Manual Capture mode
        capture_configuration = automation.CaptureConfiguration(
            capture_mode=automation.ManualCaptureMode()
        )
        # start capture
        with manager.start_capture(
                # device_id='F4241',
                device_id='EB9522BD7AEC0BB3',
                device_configuration=device_configuration,
                capture_configuration=capture_configuration) as capture:

            # run actual tests
            run(test_descriptor, nodes)

            # stop capture
            capture.stop()

            # export files
            # Add an analyzer to the capture
            analyzers = []
            for i in range(2):
                label = f'UART {i}'
                channel = 1 + i*3
                uart_analyzer = capture.add_analyzer('Async Serial', label=label, settings={
                    'Input Channel': channel,
                    'Bit Rate (Bits/s)': 1000000,
                    'Bits per Frame': '8 Bits per Transfer (Standard)',
                    'Stop Bits': '1 Stop Bit (Standard)',
                    'Parity Bit': 'No Parity Bit (Standard)',
                    'Significant Bit': 'Least Significant Bit Sent First (Standard)',
                    'Signal inversion': 'Non Inverted (Standard)',
                    'Mode': 'Normal'
                })
                analyzers.append(uart_analyzer)

            # Store output in test folder
            output_dir = test_descriptor['test_folder']

            # Export analyzer data to a CSV file
            analyzer_export_filepath = os.path.join(output_dir, 'uart.csv')
            capture.export_data_table(
                filepath=analyzer_export_filepath,
                analyzers=analyzers
            )

            # Export raw digital data to a CSV file
            capture.export_raw_data_csv(directory=output_dir, digital_channels=[0, 1, 2, 3, 4, 5])

            # Finally, save the capture to a file
            capture_filepath = os.path.join(output_dir, 'session.sal')
            capture.save_capture(filepath=capture_filepath)


def run_test(test_descriptor):
    # shutdown previous instances
    for process in ['le_audio_unicast_gateway',
                    'le_audio_unicast_headset',
                    'le_audio_broadcast_source',
                    'le_audio_broadcast_sink']:
        try:
            subprocess.run(['killall', process], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except:
            pass

    # trash all bonding information
    try:
        subprocess.call(['rm', '-f', '/tmp/btstack_*'])
    except:
        pass

    test_name = test_descriptor['name']
    test_folder = test_descriptor['test_folder']
    print('Test: %s' % test_name,    file=sys.stderr)
    print('Path: %s' % test_folder,  file=sys.stderr)

    # create test folder for everything
    os.makedirs(test_folder)

    nodes = []
    for num in range(test_descriptor['lt_count']):
        lt = Node()

        # configure headset
        if test_descriptor['mode'] == 'unicast':
            lt.set_prog('%s/le_audio_unicast_headset' % BUILD_FOLDER)
            lt.set_name('UGT{}'.format(num))
        else:
            lt.set_prog('%s/le_audio_broadcast_sink' % BUILD_FOLDER)
            lt.set_name('BGR{}'.format(num))
        lt.usb_dev = test_descriptor['devices'][lt.get_name()]
        lt.set_packet_log(os.path.join(test_folder, lt.get_name() + '.pklg'))

        # start up slave
        lt.start_process()
        nodes.append(lt)

    # run test
    try:
        print( test_folder )
        if 'logic_analyzer' in test_descriptor:
            run_with_logic_analyzer(test_descriptor, nodes)
        else:
            run(test_descriptor, nodes)

        if 'error' in test_descriptor:
            sys.exit()

        print("Test runner done")

        # post process
        if 'logic_analyzer' in test_descriptor:
            analysis_type = test_descriptor['logic_analyzer']
            if analysis_type == "true-wireless":
                test_descriptor.update(true_wireless(test_folder))
            if analysis_type == "audio-in-to-sdu-sync-ugg-to-ugt":
                test_descriptor.update(audio_in_to_sdu_sync_ugg_to_ugt(test_folder))
            if analysis_type == "audio-in-to-sdu-sync-ugt-to-ugg":
                test_descriptor.update(audio_in_to_sdu_sync_ugt_to_ugg(test_folder))
            if analysis_type == "sdu-sync-ref-to-audio-out":
                test_descriptor.update(sdu_sync_ref_to_audio_out(test_folder))
            if analysis_type == 'tx-packet-to-sdu-sync':
                test_descriptor.update(tx_packet_to_sdu_sync(test_folder))

        if 'hci_process' in test_descriptor:
            tx_name, rx_name = audio_config_to_loopback_files[test_descriptor['ac']]
            tx_file = test_folder + "/" + tx_name + '.pklg'
            rx_file = test_folder + "/" + rx_name + '.pklg'
            print(f"Process HCI traces: TX {tx_file}, RX {rx_file}")
            test_descriptor.update(process_loopback(tx_file, rx_file))

        # write config
        with open (test_folder + '/config.txt', "wt") as fout:
            write_config(fout, test_descriptor)

    except KeyboardInterrupt:
        print('Interrupted')
        test_descriptor['interrupted'] = 'EXIT'

    # except NameError:
    #     print('Run-time error')

    # shutdown
    for node in nodes:
        node.wait_for_exit()
    print("Done\n")


if __name__ == "__main__":

    for testcase_group, config in testcase_groups.items():

        # if testcase_group != '4.4.4':
        #    continue

        testcases = gmap_test_cases.testcases[testcase_group]

        for test_name, test_descriptor in testcases.items():

            # if test_name != 'GMAP/BGS/MXLT/BV-05-C':
            #     continue

            test_descriptor['name'] = test_name
            test_descriptor['iut_mode'] = 'counter'
            test_descriptor.update(config)

            # map and get audio config
            test_descriptor['ac'] = test_descriptor['ac'].lower().replace('(','').replace(')','').replace(' ','')
            lt_count = audio_configurations[test_descriptor['ac']]
            test_descriptor['lt_count'] = lt_count

            # get mode
            if test_name.startswith("GMAP/UG"):
                test_descriptor['mode'] = 'unicast'
            else:
                test_descriptor['mode'] = 'broadcast'

            # provide devices based on audio configuration
            devices = {}
            devs_regular      = 0
            devs_instrumented = 0
            for device_name, device_type in config['device_types'].items():
                if device_type == 'instrumented':
                    devices[device_name] = usb_devs_instrumented[devs_instrumented]
                    devs_instrumented += 1
                else:
                    devices[device_name] = usb_devs_regular[devs_regular]
                    devs_regular += 1
            test_descriptor['devices'] = devices

            test_folder = testcase_group + '/' + test_name.replace('/', '_')
            test_descriptor['test_folder'] = os.path.join(os.getcwd(), test_folder)

            # skip test if regenerate not requested
            if os.path.exists(test_folder):
                config_exists = os.path.exists(test_folder + '/config.txt')
                if not config_exists or regenerate:
                    shutil.rmtree(test_folder)
                else:
                    print('Test: %s (completed)' % test_name)
                    continue

            # run test (max 10 times)
            tries = 10
            done = False
            while not done:
                print(test_descriptor)
                run_test(test_descriptor)
                tries = tries - 1
                done = True

                # escalate CTRL-C
                if 'interrupted' in test_descriptor:
                    break

                # repeat on 'error'
                if 'error' in test_descriptor:
                    del test_descriptor['error']
                    if tries > 0:
                        done = False

            if 'interrupted' in test_descriptor:
                break
