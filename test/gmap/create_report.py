#!/usr/bin/env python3
import os
import sys
from datetime import datetime
import re

gmap_report_file      = "gmap_report.md"
gmap_measurement_file = "config.txt"
folders_without_config = []

test_report_template = 'gmap_report_template.md'

single_test_per_group = False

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

report_table_row = '''| {TEST_NAME:22} | {AVERAGE:6} | {MIN_VALUE:6} | {MAX_VALUE:6} |
'''

def create_table_row_for_measurement_file(measurement_path, measurement_type):
	test_name = ""
	avg_latency = 0

	with open(measurement_path, 'rt') as fin:
		for line in fin:
			if line.startswith("Test"):
				test_name = line.split(":")[1].strip()
				continue

			if line.startswith("static_latency_us"):
				avg_latency = int(float(line.split(":")[1].strip()))
				continue

			if line.startswith("dynamic_latency_min_us"):
				value = int(float(line.split(":")[1].strip()))
				if measurement_type == 'latency-min-max':
					min_value = avg_latency + value
				else:
					min_value = value
				continue

			if line.startswith("dynamic_latency_max_us"):
				value = int(float(line.split(":")[1].strip()))
				if measurement_type == 'latency-min-max':
					max_value = avg_latency + value
				else:
					max_value = value
				continue

	line_out = report_table_row.format(TEST_NAME=test_name, AVERAGE=avg_latency, MIN_VALUE=min_value,
									   MAX_VALUE=max_value)
	return line_out


def add_text(fout, text):
	fout.write(text)
	# print(text, end='')

def extract_number(test_case):
    # Search for the numeric part in the format "BV-<number>"
    match = re.search(r'BV-(\d+)', test_case)
    return int(match.group(1)) if match else float('inf')  # Return large number if no match


gmap_root = os.path.abspath(os.path.dirname(sys.argv[0])) + "/"
outfile = gmap_root + "/" + gmap_report_file

with open(outfile, 'wt') as fout:

	# add intro
	with open(test_report_template, 'rt') as fin:
		for line in fin:

			if line.startswith("DATE"):
				add_text(fout, datetime.now().strftime("%B %d, %Y %H:%M") + "  \n")

			elif line.startswith('TEST_GROUP'):
				test_group_name = line.split(':')[1].strip()

			elif line.startswith('MEASUREMENTS'):
				measurements_type = line.split(':')[1].strip()

				# latency measurements
				if measurements_type.startswith('latency'):
					test_group_path = gmap_root + "/" + test_group_name
					test_cases = os.listdir(test_group_path)
					test_cases_sorted = sorted(test_cases, key=extract_number)
					for test_case in test_cases_sorted:
						if test_case == '.DS_Store':
							continue

						test_case_path = test_group_path + "/" + test_case
						measurement_path = test_case_path + "/" + gmap_measurement_file
						if os.path.exists(measurement_path):
							add_text(fout, create_table_row_for_measurement_file(
								test_case_path + "/" + gmap_measurement_file, measurements_type))
						else:
							folders_without_config.append(test_case_path)

						if single_test_per_group:
							break

				# oscilloscope screenshots
				if measurements_type == '*.png':
					test_group_path = gmap_root + "/" + test_group_name
					test_case_pngs = os.listdir(test_group_path)
					test_case_pngs_sorted = sorted(test_case_pngs, key=extract_number)
					for test_case_png in test_case_pngs_sorted:
						test_case_name = test_case_png.replace('.png', '').replace('_','/')
						png_path = test_group_name + '/' + test_case_png
						add_text(fout, f'### {test_case_name}\n')
						add_text(fout, f'![{test_case_name}]({png_path})\n')

						if single_test_per_group:
							break

			else:
				add_text(fout, line)


for folder in folders_without_config:
	print("Config not found: " + folder)
 	
