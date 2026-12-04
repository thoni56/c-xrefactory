#!/usr/bin/env python

import time
import json
import argparse
import os

def calculate_content_length(payload):
    """Calculate the Content-Length of the JSON payload."""
    return len(payload.encode('utf-8'))

def package_lsp_frame(payload):
    """Package a JSON payload into an LSP frame."""
    content_length = calculate_content_length(payload)
    return f"Content-Length: {content_length}\r\n\r\n{payload}"

def substitute_curdir(obj, curdir):
    """Recursively substitute CURDIR in all string values of a JSON object."""
    if isinstance(obj, dict):
        return {k: substitute_curdir(v, curdir) for k, v in obj.items()}
    elif isinstance(obj, list):
        return [substitute_curdir(item, curdir) for item in obj]
    elif isinstance(obj, str):
        return obj.replace("CURDIR", curdir)
    else:
        return obj

def send_requests(file_name, delay, curdir):
    """Read JSON requests from a file and send them as LSP frames."""
    with open(file_name, 'r') as file:
        for obj in json.load(file):
            # Substitute CURDIR with actual path
            obj = substitute_curdir(obj, curdir)
            # Serialize object to JSON string
            json_payload = json.dumps(obj, indent=2)
            lsp_frame = package_lsp_frame(json_payload)
            print(f"{lsp_frame}")
            time.sleep(delay)

def main():
    parser = argparse.ArgumentParser(description="Send JSON requests from a file as LSP frames.")
    parser.add_argument("file", help="File containing JSON requests (array of JSON objects).")
    parser.add_argument("-d", "--delay", type=float, default=1.0, help="Delay between sending requests (in seconds).")
    parser.add_argument("--curdir", default=os.getcwd(), help="The value to replace CURDIR in input file (default: current working directory).")

    args = parser.parse_args()

    send_requests(args.file, args.delay, args.curdir)

if __name__ == "__main__":
    main()
