#file: $project_dir\scripts\chrome_dbg.py
# runs chrome debug session for main.html


import subprocess
import os
import sys

script_dir = os.path.dirname(os.path.abspath(__file__))


chrome_exe = r'C:\Program Files\Google\Chrome\Application\chrome.exe'

args = [
    chrome_exe,
    '--disable-web-security',
    '--user-data-dir=' + os.path.join(script_dir, "..\.chrome_dbg_profile"),
    '--no-first-run',           
    '--no-default-browser-check', 
    '--disable-sync', 
    os.path.join(script_dir, '..\main\web_interface\main.html')
]

process = subprocess.Popen(args)

    
