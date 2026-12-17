#!/usr/bin/env python3
# Builds native/ on Linux with g++ alone, where CMake is not installed: the engine library the
# players load (libopenshiina_engine.so, its C++ runtime inside as CMake links it) and the PC tools
# (scnboot, kernelcheck, gaijicheck, spacetest, moviecheck, routinecheck, arcdump, ...). The sources
# and the tools are read from CMakeLists.txt, so a file or a tool added there is built here too;
# the flags are CMakeLists.txt's (-ffp-contract=off: the archive keys are worked out with doubles).
# With CMake the same is: cmake -S native -B native/build-linux -G Ninja && cmake --build native/build-linux
#
#   python3 native/build-linux.py [build folder]     (default: native/build-linux, where the players'
#                                                     NativeEngine.targets takes the library from)
#
# Writes a Makefile into the build folder and runs make -j; run it again after a change and only
# what changed is built again, a header included (each object's .d, from -MMD).
import os
import re
import subprocess
import sys

native = os.path.dirname(os.path.abspath(__file__))
out = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(native, 'build-linux')
cmake = open(os.path.join(native, 'CMakeLists.txt'), encoding='utf-8').read()


def library(name):
    m = re.search(r'add_library\(' + name + r'\s+(?:STATIC|SHARED)\s+(.*?)\)', cmake, re.S)
    return [s for s in m.group(1).split() if s.endswith(('.c', '.cpp'))]


# The PC tools: add_executable in the branch that is not the Switch's, but those for Windows alone
desktop = cmake[cmake.index('# The engine as a library'):]
windows_only = set()
for block in re.finditer(r'\n(\s*)if\(WIN32\)(.*?)\n\1endif\(\)', desktop, re.S):
    windows_only.update(re.findall(r'add_executable\((\w+)', block.group(2)))
tools = {name: [s for s in sources.split() if s.endswith('.cpp')]
         for name, sources in re.findall(r'add_executable\((\w+)\s+(.*?)\)', desktop, re.S)
         if name not in windows_only}

include = '-Isrc -Iinclude -isystem third_party/json -isystem third_party/miniz -isystem third_party'
cxx = ('g++ -std=c++20 -fPIC -O3 -DNDEBUG -fvisibility=hidden -fvisibility-inlines-hidden -Wall -Wextra '
       f'-ffp-contract=off -fwrapv -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES {include}')
cc = f'gcc -fPIC -O3 -DNDEBUG -w -DSTB_VORBIS_NO_STDIO -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES {include}'

core = [(s, cxx) for s in library('openshiina_core') + library('openshiina_audio')]
core += [(s, cc) for s in library('audio_codecs') + library('miniz')]
own = ['src/api/Engine.cpp'] + [s for sources in tools.values() for s in sources]


def obj(source):
    return os.path.join(out, source.replace('/', '_') + '.o')


archive = os.path.join(out, 'libopenshiina_core.a')
engine = os.path.join(out, 'libopenshiina_engine.so')
rules = [f'all: {engine} ' + ' '.join(os.path.join(out, t) for t in tools),
         f'{archive}: ' + ' '.join(obj(s) for s, _ in core) + '\n\trm -f $@ && ar rcs $@ $^',
         f'{engine}: {obj("src/api/Engine.cpp")} {archive}\n\tg++ -shared -o $@ {obj("src/api/Engine.cpp")} '
         f'-Wl,--whole-archive {archive} -Wl,--no-whole-archive -static-libstdc++ -static-libgcc -lpthread']
for name, sources in tools.items():
    objects = ' '.join(obj(s) for s in sources)
    rules.append(f'{os.path.join(out, name)}: {objects} {archive}\n\tg++ -o $@ {objects} {archive} -lpthread')
for source, command in core + [(s, cxx) for s in own]:
    rules.append(f'{obj(source)}: {native}/{source}\n\tcd {native} && {command} -MMD -MP -c {source} -o {obj(source)}')
# The headers each object was built from (gcc -MMD), so that a changed header builds them again
rules.append(f'-include $(wildcard {out}/*.d)')

os.makedirs(out, exist_ok=True)
with open(os.path.join(out, 'Makefile'), 'w', encoding='utf-8') as makefile:
    makefile.write('\n\n'.join(rules) + '\n')
print(f'{len(core) + len(own)} sources, the engine and {len(tools)} tools ({", ".join(tools)}) into {out}', flush=True)
# (run from native/, where the .d files' paths start)
sys.exit(subprocess.call(['make', '-j', str(os.cpu_count() or 4), '-C', native, '-f', os.path.join(out, 'Makefile')]))
