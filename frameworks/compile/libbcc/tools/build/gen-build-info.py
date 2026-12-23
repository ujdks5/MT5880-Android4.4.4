#!/usr/bin/env python
#
# Copyright (C) 2012 The Android Open Source Project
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

# Generates BuildInfo.cpp on stdout from the libbcc dependencies.
import hashlib
import os
import sys
import time


def main():
    build_time = time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime())
    deps = sys.argv[2:]
    h = hashlib.sha1()
    for path in deps:
        if not os.path.isfile(path):
            continue
        h.update(os.path.basename(path).encode('utf-8'))
        with open(path, 'rb') as f:
            while True:
                buf = f.read(65536)
                if not buf:
                    break
                h.update(buf)
    blob = h.hexdigest()
    rev = "unknown"
    if os.path.isdir(os.path.join(sys.argv[1], '.git')):
        try:
            import subprocess
            rev = subprocess.check_output(
                ['git', '-C', sys.argv[1], 'rev-parse', 'HEAD']).strip().decode('ascii')
        except Exception:
            pass

    sys.stdout.write(
        '#include "bcc/Config/BuildInfo.h"\n'
        'namespace bcc {\n'
        'const char *BuildInfo::GetBuildTime() { return "%s"; }\n'
        'const char *BuildInfo::GetBuildRev() { return "%s"; }\n'
        'const char *BuildInfo::GetBuildSourceBlob() { return "%s"; }\n'
        '}  // namespace bcc\n' % (build_time, rev, blob))


if __name__ == '__main__':
    main()
