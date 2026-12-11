#!/usr/bin/env python3
"""Print the name of a .c file whose path in this directory takes the same slot in the
server's file table as first.c: hashFun() (src/hash.c) modulo MAX_FILES (src/constants.h)."""
import os, sys

MAX_FILES = 50000
M = 0xffffffff

def hash_fun(s):
    h = 0
    for ch in s.encode():
        h = (h + ch) & M
        h = (h + (h << 10)) & M
        h ^= h >> 6
    h = (h + (h << 3)) & M
    h ^= h >> 11
    h = (h + (h << 15)) & M
    return h

directory = sys.argv[1]
slot = hash_fun(os.path.join(directory, 'first.c')) % MAX_FILES
n = 0
while hash_fun(os.path.join(directory, f'colliding{n}.c')) % MAX_FILES != slot:
    n += 1
print(f'colliding{n}.c')
