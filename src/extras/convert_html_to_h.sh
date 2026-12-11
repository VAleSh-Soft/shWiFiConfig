#!/bin/bash
python3 temp/html_to_h.py temp/c_page.html -n CONFIG_PAGE -o c_page.h
python3 temp/html_to_h.py temp/c_page_mini.html -n MINI_CONFIG_PAGE -o c_page_mini.h
