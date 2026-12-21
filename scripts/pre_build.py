#!/usr/bin/env python3
"""
PlatformIO pre-build script for ESP32 Alarm System
Generates sdkconfig from target-specific defaults and handles multi-target builds
"""

import os
import sys
import shutil
import subprocess
from pathlib import Path

# Get project directory
PROJECT_DIR = Path(os.environ.get('PROJECT_DIR', '.'))
PLATFORMIO_ENV = os.environ.get('PIOENV', 'esp32s3')

# Target to sdkconfig mapping
TARGET_SDKCONFIG = {
    'esp32': 'sdkconfig.defaults',
    'esp32-wrover': 'sdkconfig.defaults',
    'esp32s2': 'sdkconfig.esp32s2',
    'esp32s3': 'sdkconfig.esp32s3',
    'esp32s3-wrover': 'sdkconfig.esp32s3',
    'esp32c3': 'sdkconfig.esp32c3',
    'esp32c6': 'sdkconfig.esp32c6',
    'esp32h2': 'sdkconfig.esp32h2',
    'esp32h4': 'sdkconfig.esp32h4',
    'esp32p4': 'sdkconfig.esp32p4',
    'fortis-v1-esp32': 'sdkconfig.defaults',
    'fortis-v2-esp32s3': 'sdkconfig.esp32s3',
}

def get_target_from_env(env_name):
    """Extract target from PlatformIO environment name"""
    # Remove custom board prefix
    for prefix in ['fortis-v1-', 'fortis-v2-']:
        if env_name.startswith(prefix):
            return env_name[len(prefix):]
    return env_name

def copy_sdkconfig():
    """Copy target-specific sdkconfig to build directory"""
    target = get_target_from_env(PLATFORMIO_ENV)
    sdkconfig_file = TARGET_SDKCONFIG.get(target, 'sdkconfig.defaults')
    
    src = PROJECT_DIR / sdkconfig_file
    dst = PROJECT_DIR / 'sdkconfig'
    
    if src.exists():
        shutil.copy2(src, dst)
        print(f"[pre_build] Copied {sdkconfig_file} -> sdkconfig for target {target}")
    else:
        print(f"[pre_build] Warning: {sdkconfig_file} not found, using defaults")
        # Create minimal sdkconfig
        with open(dst, 'w') as f:
            f.write(f"# Auto-generated for {target}\n")

def run_idf_menuconfig():
    """Run idf.py menuconfig if requested"""
    if os.environ.get('PIO_IDF_MENUCONFIG') == '1':
        try:
            subprocess.run(['idf.py', 'menuconfig'], check=True, cwd=PROJECT_DIR)
        except FileNotFoundError:
            print("[pre_build] idf.py not found in PATH")
        except subprocess.CalledProcessError as e:
            print(f"[pre_build] menuconfig failed: {e}")

def generate_partitions_c():
    """Generate partitions.c from CSV for ESP-IDF"""
    partitions_csv = PROJECT_DIR / 'partitions.csv'
    if partitions_csv.exists():
        try:
            # Use ESP-IDF's partition tool
            subprocess.run([
                sys.executable, '-m', 'esptool',
                '--chip', 'auto',
                'partition_table', str(partitions_csv)
            ], cwd=PROJECT_DIR, check=False)
        except Exception:
            pass

if __name__ == '__main__':
    copy_sdkconfig()
    run_idf_menuconfig()
    generate_partitions_c()