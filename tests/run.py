#!/usr/bin/env python3
"""Compile and exercise Buddy Orb firmware modules on the host.

Usage: python3 tests/run.py [--arduinojson /path/to/ArduinoJson]
By default, uses PlatformIO's dependencies after `pio run`.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FIRMWARE = ROOT / 'firmware/BuddyOrb'


def arduinojson_path(path=None):
    if path is None:
        path = ROOT / '.pio/libdeps/lolin_s2_mini/ArduinoJson'
    path = Path(path).resolve()
    if (path / 'src/ArduinoJson.h').exists():
        path /= 'src'
    if not (path / 'ArduinoJson.h').exists():
        raise SystemExit('ArduinoJson absent. Lancez pio run ou indiquez --arduinojson /chemin/ArduinoJson.')
    return path


def run_tests(path=None, suites=None):
    include = arduinojson_path(path)
    suites = suites or ('config_input', 'crypto', 'clock', 'clock_service', 'gif_service',
                        'nicemcu_status', 'nicemcu_candles', 'nicemcu_crypto',
                        'nicemcu_navigation', 'nicemcu_weather', 'nicemcu_buddy',
                        'nicemcu_smart_buddy', 'nicemcu_multi_buddy')
    nicemcu = ROOT / 'firmware/NiceMCU'
    with tempfile.TemporaryDirectory(prefix='buddy-orb-tests-') as directory:
        for suite in suites:
            binary = Path(directory) / suite
            sources = [ROOT / f'tests/native/{suite}_test.cpp', FIRMWARE / 'logic.cpp',
                       FIRMWARE / 'config_logic.cpp', FIRMWARE / 'state.cpp']
            if suite in ('nicemcu_status', 'nicemcu_candles'):
                sources = [sources[0]]
            if suite == 'nicemcu_navigation':
                sources = [sources[0], nicemcu / 'navigation.cpp',
                           nicemcu / 'smart_buddy.cpp', nicemcu / 'smart_preferences.cpp',
                           nicemcu / 'buddy/StateManager.cpp']
            if suite == 'nicemcu_buddy':
                sources = [sources[0], *sorted((nicemcu / 'buddy').glob('*.cpp'))]
            if suite == 'nicemcu_smart_buddy':
                sources = [sources[0], nicemcu / 'smart_buddy.cpp',
                           nicemcu / 'smart_preferences.cpp',
                           nicemcu / 'buddy/StateManager.cpp',
                           nicemcu / 'buddy/ProtocolParser.cpp']
            if suite == 'nicemcu_multi_buddy':
                sources = [sources[0], nicemcu / 'multi_buddy.cpp',
                           nicemcu / 'smart_buddy.cpp',
                           nicemcu / 'buddy/StateManager.cpp',
                           nicemcu / 'buddy/AnimationEngine.cpp',
                           nicemcu / 'buddy/ProtocolParser.cpp']
            if suite == 'clock_service':
                sources.append(FIRMWARE / 'clock.cpp')
            if suite == 'gif_service':
                sources.append(FIRMWARE / 'gif_player.cpp')
            extra_includes = []
            if suite == 'nicemcu_crypto':
                sources.extend([nicemcu / 'crypto_dashboard.cpp', nicemcu / 'crypto_preferences.cpp'])
            if suite == 'nicemcu_weather':
                sources.append(nicemcu / 'clock_weather.cpp')
            if suite in ('nicemcu_crypto', 'nicemcu_weather', 'nicemcu_navigation',
                         'nicemcu_smart_buddy', 'nicemcu_multi_buddy'):
                extra_includes = ['-I', str(nicemcu), '-I', str(ROOT / 'tests/native/nicemcu_stubs')]
            subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                            '-I', str(include), '-I', str(FIRMWARE), '-I', str(ROOT / 'tests/native'),
                            *extra_includes, *map(str, sources), '-o', str(binary)], check=True)
            subprocess.run([str(binary)], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--arduinojson', type=Path)
    args = parser.parse_args()
    run_tests(args.arduinojson)
