#!/usr/bin/env python
#
# Copyright (C) 2011-2012 The Android Open Source Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

# Reads libbcc-config.mk on stdin and emits ConfigFromMk.h on stdout.
import re
import sys

print('/* Generated from libbcc-config.mk by gen-config-from-mk.py */')
print('#ifndef BCC_CONFIG_CONFIG_FROM_MK_H')
print('#define BCC_CONFIG_CONFIG_FROM_MK_H')
seen = set()
for line in sys.stdin:
    m = re.match(r'^\s*(libbcc_[A-Za-z0-9_]+)\s*:=\s*(\d+)\s*(?:#.*)?$', line)
    if m and m.group(1) not in seen:
        seen.add(m.group(1))
        print('#define %s %s' % (m.group(1), m.group(2)))
print('#endif  // BCC_CONFIG_CONFIG_FROM_MK_H')
