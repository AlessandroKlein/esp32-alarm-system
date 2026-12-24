#!/usr/bin/env python3
"""
PlatformIO extra script for ESP32 Alarm System
Adds component paths for ESP-IDF build
"""

import os
import sys
import shutil
from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()

# Get project directory
project_dir = env.get('PROJECT_DIR')

# Add extra component directories - minimal set for esp32-web target
pio_env = env.get('PIOENV', 'esp32s3')
if pio_env == 'esp32-web':
    extra_components = [
        os.path.join(project_dir, 'components', 'web_interface'),
        os.path.join(project_dir, 'components', 'storage'),
        os.path.join(project_dir, 'components', 'ethernet'),
        os.path.join(project_dir, 'main'),
    ]
else:
    extra_components = [
        os.path.join(project_dir, 'components'),
        os.path.join(project_dir, 'main'),
    ]

# Add to ESP-IDF component paths
for comp_dir in extra_components:
    if os.path.exists(comp_dir):
        env.Append(EXTRA_COMPONENT_DIRS=comp_dir)
        print(f"[pio_extra] Added component directory: {comp_dir}")

# Also ensure EXTRA_COMPONENT_DIRS is passed to cmake
existing = env.get('CMAKE_EXTRA_ARGS', [])
for comp_dir in extra_components:
    if os.path.exists(comp_dir):
        existing.append('-DEXTRA_COMPONENT_DIRS=' + comp_dir)

env.Replace(CMAKE_EXTRA_ARGS=existing)

target = env.get('PIOENV', 'esp32s3')

# Copy sdkconfig based on target
sdkconfig_map = {
    'esp32': 'sdkconfig.defaults',
    'esp32-web': 'sdkconfig.esp32-web',
    'esp32s2': 'sdkconfig.esp32s2',
    'esp32s3': 'sdkconfig.esp32s3',
    'esp32c3': 'sdkconfig.esp32c3',
    'esp32c6': 'sdkconfig.esp32c6',
    'esp32h2': 'sdkconfig.esp32h2',
    'esp32h4': 'sdkconfig.esp32h4',
    'esp32p4': 'sdkconfig.esp32p4',
}

sdkconfig_file = sdkconfig_map.get(target, 'sdkconfig.defaults')
src = os.path.join(project_dir, sdkconfig_file)
dst = os.path.join(project_dir, 'sdkconfig')

if os.path.exists(src):
    shutil.copy2(src, dst)
    print(f"[pio_extra] Copied {sdkconfig_file} -> sdkconfig for target {target}")

# Ensure sdkconfig exists
if not os.path.exists(dst):
    with open(dst, 'w') as f:
        f.write("# Auto-generated sdkconfig\n")