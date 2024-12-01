#!/usr/bin/env python3
import os
import sys

gmap_report_file      = "gmap_report.md"
gmap_measurement_file = "config.txt"
folders_without_config = []

test_report_into = 'gmap_report_intro.md'

test_group_meta = {
	"4.4.1.1" : {
		"title": "Audio In to SDU Sync max latency, UGG to UGT – UGG",
		"intro": "",
	    "measurements": 'config.txt'
	},
	"4.4.1.2" : {
		"title": "Audio In to SDU Sync max latency – BGS",
		"intro": "",
	    "measurements": 'config.txt'
	},
	"4.4.2.1" : {
		"title": "SDU Sync to Audio Out max latency – UGT",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.4.2.2" : {
		"title": "SDU Sync to Audio Out max latency – BGR",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.4.3.1" : {
		"title": "Audio In to SDU Sync max latency, UGT to UGG – UGT",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.4.3.2" : {
		"title": "SDU Sync to Audio Out max latency, UGT to UGG – UGG",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.4.4" : {
		"title": "UGG Max Total Latency in both directions",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.5.1"   : {
		"title": "Audio output synchronization between two UGT devices",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.5.2": {
		"title": "Audio output synchronization between two BGR devices",
		"intro": "",
		"measurements": 'config.txt'
	},
	"4.5.3": {
		"title": "Audio output synchronization between two Audio Outs from a single UGT",
		"intro": "",
		"measurements": '*.png'
	},
	"4.5.4": {
		"title": "Audio output synchronization between two Audio Outs from a single BGR",
		"intro": "",
		 "measurements": '*.png'
	},
}

report_group_header = '''

## {TEST_GROUP_TITLE}
'''

report_table_header = '''
| Test Case | Average Latency (us) | Min. Jitter (us) | Max. Jitter (us)|
|-----------|----------------------|------------------|-----------------|
'''

report_table_row = '''| {TEST_NAME:22} | {AVG_LATENCY:6} | {MIN_JITTER:6} | {MAX_JITTER:6} |
'''

def create_table_row_for_measurement_file(measurement_path):
	test_name = ""
	avg_latency = 0
	min_jitter = 0
	max_jitter = 0

	with open(measurement_path, 'rt') as fin:
		for line in fin:
			if line.startswith("Test"):
				test_name = line.split(":")[1].strip()
				continue

			if line.startswith("static_latency_us"):
				avg_latency = int(float(line.split(":")[1].strip()))
				continue

			if line.startswith("dynamic_latency_min_us"):
				min_jitter = int(float(line.split(":")[1].strip()))
				continue

			if line.startswith("dynamic_latency_max_us"):
				max_jitter = int(float(line.split(":")[1].strip()))
				continue

	line_out = report_table_row.format(TEST_NAME=test_name, AVG_LATENCY=avg_latency, MIN_JITTER=min_jitter,
									   MAX_JITTER=max_jitter)
	return line_out


def add_text(fout, text):
	fout.write(text)
	# print(text, end='')


gmap_root = os.path.abspath(os.path.dirname(sys.argv[0])) + "/"
outfile = gmap_root + "/" + gmap_report_file

with open(outfile, 'wt') as fout:

	# add intro
	with open(test_report_into, 'rt') as fin:
		test_report_into = fin.read()
		add_text(fout, test_report_into)

	# iterate over list of test groups
	for test_group_name, test_group_info in test_group_meta.items():

		# chapter header
		if len(test_group_info['title']) > 0:
			test_group_title = test_group_name + " - " + test_group_info['title']
		else:
			test_group_title = test_group_name
		add_text(fout, report_group_header.format(TEST_GROUP_TITLE=test_group_title))

		# intro
		add_text(fout, test_group_info['intro'])

		if 'measurements' in test_group_info:
			measurements_type = test_group_info['measurements']

			# latency measurements
			if measurements_type == 'config.txt':
				add_text(fout,report_table_header)
				test_group_path = gmap_root + "/" + test_group_name
				test_cases = os.listdir(test_group_path)
				for test_case in test_cases:
					if test_case == '.DS_Store':
						continue

					test_case_path = test_group_path + "/" + test_case
					measurement_path = test_case_path+"/"+gmap_measurement_file
					if os.path.exists(measurement_path):
						add_text(fout, create_table_row_for_measurement_file(test_case_path+"/"+gmap_measurement_file))
					else:
						folders_without_config.append(test_case_path)

			# oscilloscope screenshots
			if measurements_type == '*.png':
				test_group_path = gmap_root + "/" + test_group_name
				test_case_pngs = os.listdir(test_group_path)
				for test_case_png in test_case_pngs:
					test_case_name = test_case_png.replace('.png','')
					png_path = test_group_name + '/' + test_case_png
					add_text(fout, f'### {test_case_name}\n')
					add_text(fout, f'![{test_case_name}]({png_path})\n')


for folder in folders_without_config:
	print("Config not found: " + folder)
 	
