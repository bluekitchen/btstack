#!/usr/bin/env python3
import re

import pdfplumber
import sys

# dictionary with chapters as keys and dictionary of tests as value

# chapter_gmap_tests = {
#     'ch1' : {
#         'test1' : {header:value, header:value},
#         ...
#     }
# }

chapter_gmap_tests = {}

test_case_name_pattern = r'^([A-Z0-9]+(?:/[A-Z0-9]+)*/BV-\d+-[CIV])'

header_mapping = {
    'Audio'              : 'ac',
    'Audio Configuration': 'ac',

    'UGG to'     : 'qos_ugg_to_ugt',
    'UGG to UGT' : 'qos_ugg_to_ugt',
    
    'UGT to'     : 'qos_ugt_to_ugg',
    'UGT to UGG' : 'qos_ugt_to_ugg',
}

def get_test_case_name(text):
    match = re.match(test_case_name_pattern, text)
    if match:
        return match.group(1)
    else:
        return None

def get_table_headers_row(row):
    global header_mapping

    headers_row = []
    for field in row:
        if field is None:
            continue
        if field == '':
            continue

        field = field.replace("\n", " ")
        if field in header_mapping.keys():
            field = header_mapping[field]
            
        headers_row.append(field)
    return headers_row


def get_test_case_data(row, expected_row_len, header_index_legend, header_index_lower_tester):
    test_case_data = []
    for field in row:
        if field is None:
            continue
        test_case_data.append(field.replace("\n", " "))

    if (len(test_case_data) != expected_row_len):
        print("ASSERT!")
        print(test_case_data)
        return

    # convert Lower Tester value to int
    if header_index_lower_tester > 0:
        test_case_data[header_index_lower_tester] = int(test_case_data[header_index_lower_tester])

    #  remove field
    if header_index_legend > 0:
        test_case_data.remove(test_case_data[header_index_legend])

    # remove "Test Case" field
    test_case_data.remove(test_case_data[0])
    return test_case_data

def extract_section_titles_from_pdf(pdf, section_titles):
    outlines = pdf.doc.get_outlines()
    for (level, title, dest, a, se) in outlines:
        section_titles.append(title.strip())

def extract_tables_from_pdf(pdf_path):
    global chapter_gmap_tests

    section_titles = []
    with pdfplumber.open(pdf_path) as pdf:
        extract_section_titles_from_pdf(pdf, section_titles)
        
        test_name = None
        current_section_title = ""

        for page_number, page in enumerate(pdf.pages, start=1):
            # Extract tables from the page
            text = page.extract_text()
            for line in text.split('\n'):
                # Example: Match lines with "Chapter" and a number or custom criteria
                if line in section_titles:
                    current_section_title = line
                    

            tables = page.extract_tables()
            
            if tables == []:
                continue

            if current_section_title not in chapter_gmap_tests.keys():
                chapter_gmap_tests[current_section_title] = {}
            
            table_headers = []
            # Process each table on the page
            for table_index, table in enumerate(tables, start=1):
                # find all IOPT Tests
                skip_table = False
                table_found = False

                header_index_legend = -1
                header_index_lower_tester = -1
                edited_table_headers = []

                for row in table:
                    if skip_table:
                        continue

                    for field in row:
                        if skip_table:
                            continue

                        if field is None:
                            continue

                        if field.startswith("TCID"):
                            skip_table = True
                            continue

                        if field.startswith("Item"):
                            skip_table = True
                            continue

                        if field.startswith("Test Case"):
                            table_found = True
                            # extract original header
                            table_headers = get_table_headers_row(row) 

                            # edit original header
                            i = 0
                            edited_table_headers = []
                            for header in table_headers:
                                if header.startswith("Legend"):
                                    header_index_legend = i
                                elif header.startswith("Lower"):
                                    header_index_lower_tester = i
                                else:
                                    if i > 0:
                                        edited_table_headers.append(header)
                                i = i + 1


                        if table_found:
                            test_case_name = get_test_case_name(field)
                            if test_case_name != None:
                                # print(test_case_name)
                                # print(get_test_case_data(row, table_headers))
                                test_case_data = get_test_case_data(row, len(table_headers), header_index_legend, header_index_lower_tester)

                                chapter_gmap_tests[current_section_title][test_case_name] = {}
                                for i in range(0, len(edited_table_headers)):
                                    chapter_gmap_tests[current_section_title][test_case_name][edited_table_headers[i]] = test_case_data[i]
                                



def write_test_mapping(txt_file, chapter_gmap_tests):
    with open(txt_file, 'w') as file:
        file.write("testcases = {\n")
        for chapter_name in chapter_gmap_tests.keys():
            
            if len(chapter_gmap_tests[chapter_name]) == 0:
                continue

            file.write("\n    # " + chapter_name + "\n")
            
            chapter_name_short = chapter_name.split(" ")[0]
            tc_chapter_name_quoted = f"'{chapter_name_short}'" + " : {"

            file.write("    " + tc_chapter_name_quoted + "\n")
            tests_in_chapter = chapter_gmap_tests[chapter_name]

            for test_name in tests_in_chapter:
                tc_name_quoted = f"'{test_name}'"
                line = "    " + tc_name_quoted.ljust(30) + " : {"
                for (key, value) in tests_in_chapter[test_name].items():
                    field_quoted = f"'{key}' : '{value}', "
                    line = line + field_quoted
                line = "    " + line + '},'
                file.write(line + "\n")
            file.write("    },\n")
        file.write("}\n")


# parse TS and export as txt file
pdf_path = 'GMAP.TS.p0.pdf'  # Replace with your PDF path
extract_tables_from_pdf(pdf_path)

write_test_mapping("gmap_test_cases.py", chapter_gmap_tests)




