# Makes a header (menu_shaders.h, scene_shaders.h) from the .hlsl files' compiled form, so that one source serves Metal and Vulkan.
# usage: python3 -I build.py <folder with the .dxbc of each> <folder with dxbc_compiler and spirv-cross> <menu_shaders.h> v_menu p_menu p_blur
#    or: python3 -I build.py <the same two> <scene_shaders.h> v_scene p_scene v_shade p_shade v_full p_final
# The .dxbc come from Windows' own compiler (src/tools/ui_trial/hlsl_compile.cpp); versions and build of the two tools: src/tools/ui_trial/README.md.
import os
import struct
import subprocess
import sys

DECORATE, VARIABLE, POINTER, IMAGE, SAMPLER, SAMPLED_IMAGE, STRUCT = 71, 59, 32, 25, 26, 27, 30
BINDING, SET = 33, 34
ROWS = 'rows'  # a storage buffer: a structure in storage class 12


def for_sdl(code, vertex):
    """Gives textures, samplers and constants the sets and numbers SDL expects (SDL_CreateGPUShader): each kind counted from 0."""
    w = list(struct.unpack('<%dI' % (len(code) // 4), code))
    ops, i = [], 5
    while i < len(w):
        ops.append((w[i] & 0xffff, i))
        i += w[i] >> 16
    kind = {w[i + 1]: op for op, i in ops if op in (IMAGE, SAMPLER, SAMPLED_IMAGE, STRUCT)}
    pointee = {w[i + 1]: w[i + 3] for op, i in ops if op == POINTER}
    resource = {w[i + 2]: ROWS if w[i + 3] == 12 else kind.get(pointee[w[i + 1]]) for op, i in ops if op == VARIABLE}
    decorations = [i for op, i in ops if op == DECORATE and resource.get(w[i + 1])]
    for k in (IMAGE, SAMPLER, STRUCT, ROWS):
        for number, i in enumerate(sorted((i for i in decorations if w[i + 2] == BINDING and resource[w[i + 1]] == k), key=lambda i: w[i + 3])):
            w[i + 3] = number
    for i in decorations:
        if w[i + 2] == SET:
            w[i + 3] = (1 if vertex else 3) if resource[w[i + 1]] == STRUCT else (0 if vertex else 2)
    return struct.pack('<%dI' % len(w), *w)


def main():
    source, tools, out, *names = sys.argv[1:]
    text = ['// Made by shaders/build.py from %s; not edited by hand.' % (', '.join(n + '.hlsl' for n in names[:-1]) + ' and ' + names[-1] + '.hlsl'), '#pragma once', '#include <cstdint>', '', 'namespace pes::platform::shaders {', '']
    for name in names:
        spv = os.path.join(source, name + '.spv')
        subprocess.run([os.path.join(tools, 'dxbc_compiler'), '--no-colors', '--no-debug', '--spv', spv, os.path.join(source, name + '.dxbc')], check=True, stdout=subprocess.DEVNULL)
        with open(spv, 'rb') as f:
            code = for_sdl(f.read(), name[0] == 'v')
        with open(spv, 'wb') as f:
            f.write(code)
        metal = subprocess.run([os.path.join(tools, 'spirv-cross'), spv, '--msl', '--msl-version', '20300'], check=True, capture_output=True, text=True).stdout
        words = ['0x%08x' % v for v in struct.unpack('<%dI' % (len(code) // 4), code)]
        text += ['constexpr char %s_metal[] = R"(%s)";' % (name, metal.rstrip()), '', 'constexpr uint32_t %s_vulkan[] = {' % name]
        text += ['    ' + ', '.join(words[i:i + 12]) + ',' for i in range(0, len(words), 12)] + ['};', '']
    text += ['}  // namespace pes::platform::shaders', '']
    with open(out, 'w') as f:
        f.write('\n'.join(text))


main()
