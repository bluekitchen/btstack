#!/usr/bin/env python3
#
# Perform GMAP Test Cases
#
# Copyright 2024 BlueKitchen GmbH
#

import os
import subprocess
import sys
import time
import signal
import select
import fcntl
import shutil
import datetime
import gmap_combined_latencies

# tester config
debug      = False
regenerate = False
usb_devs_gateway = '/dev/tty.usbmodemC4449C7C2A391'
usb_devs_headset = ['/dev/tty.usbmodem111401', '/dev/tty.usbmodem112401']

class Node:

    def __init__(self):
        self.prog = 'none'
        self.usb_dev = 'none'
        self.name = 'node'
        self._got_line = False
        self.peer_addr = None
        self.failure   = None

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
        args = ["stdbuf", "-oL", self.prog, '-u', self.usb_dev] + extra
        print('%s - "%s"' % (self.name, ' '.join(args)))
        self.p = subprocess.Popen(args, bufsize=0, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (self.stdin, self.stdout) = (self.p.stdin, self.p.stdout)
        self.linebuffer = ''

    def set_packet_log(self, path):
        self.packet_log = path

    def get_packet_log(self):
        return self.packet_log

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

audio_config_to_ugt = {
    'ac3'    : { 'UGT0': 'b', },
    'ac5'    : { 'UGT0': 'a', },
    'ac7ii'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac8i'   : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac8ii'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac11i'  : { 'UGT0': 'c', 'UGT1': 'd' },
    'ac11ii' : { 'UGT0': 'c', 'UGT1': 'd' },
}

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
                if line.startswith('Packet Log: '):
                    path = line.split(': ')[1]
                    node.set_packet_log(path)
                    print('%s log %s' % (node.get_name(), path))
                elif line.startswith('RSI ready.'): #line.startswith( 'Please select speaker' ):
                    audio_config = test_descriptor['ac']
                    ac_for_ugt = audio_config_to_ugt[ audio_config ]
                    node.write( ac_for_ugt[node.get_name()] )
                elif line.startswith( 'Start Advertising' ):
                    # up and running
                    nodes_ready += 1
                    if nodes_ready == test_descriptor['lt_count']:
                        gateway = Node()
                        gateway.set_prog('../../port/posix-h4/build/le_audio_unicast_gateway')
                        gateway.set_name('UGG')
                        gateway.usb_dev = usb_devs_gateway
                        extra_args = []
                        extra_args += [ '-m' ]
                        extra_args += [ '-o', 'counter' ]
                        extra_args += [ '--audio_config', test_descriptor['ac']]
                        extra_args += [ '--speaker_set_name', test_descriptor['qos_ugg_to_ugt']]
                        extra_args += [ '--microphone_set_name', test_descriptor['qos_ugt_to_ugg']]
                        gateway.start_process(extra_args)
                        nodes.append(gateway)
                elif line.startswith('Please select speaker'):
                    node.write('a')
                elif line.startswith('Please select sample'):
                    node.write( 's' )
                elif line.startswith('EXIT'):
                    nodes_ready -= 1
                    if nodes_ready < 0:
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
        'header',
        '---',
        'qos_ugt_to_ugg',
        'qos_ugg_to_ugt',
    ]

    # header
    fout.write('Test: %s\n' % test_descriptor['name'])
    fout.write('Date: %s\n' % str(datetime.datetime.now()))
    fout.write('\n')
    fout.write(test_descriptor['latency_measurement'])
    attribute_len = 28
    value_len     = 35
    format_string = '%%-%us|%%-%us|%%-%us\n' % (attribute_len, value_len, value_len)


def run_test(test_descriptor):
    # shutdown previous sm_test instances
    try:
        subprocess.run(['killall', 'le_audio_unicast_gateway'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(['killall', 'le_audio_unicast_headset'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except:
        pass

    # trash all bonding informatino
    try:
        subprocess.call(['rm', '-f', '/tmp/btstack_*'])
    except:
        pass

    test_name = test_descriptor['name']
    print('Test: %s' % test_name,  file=sys.stderr)

    nodes = []
    for num in range(test_descriptor['lt_count']):
        ugt = Node()

        # configure headset
        ugt.set_prog('../../port/posix-h4/build/le_audio_unicast_headset');
        ugt.set_name('UGT{}'.format(num))
        ugt.usb_dev = usb_devs_headset[num]

         # start up slave
        ugt.start_process()
        nodes.append(ugt)

    # run test
    try:
        run(test_descriptor, nodes)
        if 'error' in test_descriptor:
            sys.exit()
            raise NameError(test_descriptor['error'])

        test_folder =  test_descriptor['test_folder']

        # check result
        test_ok = True

        # rename folder if test not ok
        if not test_ok:
            test_folder = 'TEST_FAIL-' + test_folder
        print( test_folder )
        # move hci logs into result folder
        os.makedirs(test_folder)
        for node in nodes:
            shutil.move(node.get_packet_log(), test_folder + '/' + node.get_name() + '.pklg')

        # write config
        with open (test_folder + '/config.txt', "wt") as fout:
            write_config(fout, test_descriptor)

    except KeyboardInterrupt:
        print('Interrupted')
        test_descriptor['interrupted'] = 'EXIT'

    except NameError:
        print('Run-time error')

    # shutdown
    for node in nodes:
        node.wait_for_exit()
    print("Done\n")


if __name__ == "__main__":
    for test_name in gmap_combined_latencies.testcases:
        test_descriptor = gmap_combined_latencies.testcases[test_name]
        test_descriptor['name'] = test_name

        test_folder = test_name.replace('/', '_')
        test_descriptor['test_folder'] = test_folder

        # skip test if regenerate not requested
        if os.path.exists(test_folder):
            if regenerate:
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
