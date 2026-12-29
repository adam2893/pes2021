# The layers of the program (user decision of 2026-12-29 on the renderer, guide 10.2): a graphics, window or input library is seen by src/platform/sdl/ alone.
# Interface, career, match and formats hand out plain data. usage: python3 -I src/tools/check_layers.py [--self-test]
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
LIBRARY = re.compile(r'\bSDL_?\w*|\b(?:MTL|CAMetal|ID3D|IDXGI|Vk)[A-Z0-9]\w*|\bbgfx\b|\b(?:DXBC|DXIL|SPIRV|MSL)\b')
SYSTEM = re.compile(r'#\s*include\s*<(?:windows|unistd|d3d\w*|vulkan\S*|Metal\S*|SDL\S*|sys/\S*|dlfcn|pthread)', re.I)
OWN = re.compile(r'#\s*include\s*"(?:\S*/)?(?:sdl/|menu_renderer|menu_shaders|menu_input)')
PLATFORM = re.compile(r'#\s*include\s*"(?:platform/|\S*menu_window|\S*window\.h)')
MAIN = '#include <SDL3/SDL_main.h>'   # the program's entry on Windows and iOS
COMMENT = re.compile(r'//.*')
TEXT = re.compile(r'"(?:[^"\\]|\\.)*"')


def faults(path, text):
    """Lines of a source that break the rule; `path` is relative to src/."""
    inner = not path.startswith('platform/')
    found = []
    for number, line in enumerate(text.splitlines(), 1):
        code = COMMENT.sub('', line if line.lstrip().startswith('#') else TEXT.sub('""', line))
        if path == 'platform/main.cpp' and code.strip() == MAIN:
            continue
        if LIBRARY.search(code) or OWN.search(code) or (inner and (SYSTEM.search(code) or PLATFORM.search(code))):
            found.append(f'src/{path}:{number}: {line.strip()[:120]}')
    return found


def self_test():
    assert faults('game/a.cpp', 'SDL_GPUTexture* t;') and faults('engine/ui/a.h', '#include <SDL3/SDL.h>') and faults('screens/a.cpp', '#include "sdl/menu_renderer.h"')
    assert faults('platform/menu_cli.cpp', 'SDL_Init(0);') and faults('platform/menu_cli.h', '#include "sdl/menu_input.h"') and faults('game/a.cpp', '#include <windows.h>')
    assert faults('screens/a.cpp', '#include "platform/menu_window.h"') and faults('game/a.cpp', 'VkImage i;') and faults('engine/a.cpp', 'auto f = Format::DXIL;')
    assert not faults('platform/main.cpp', MAIN + '  // entry') and not faults('game/a.cpp', '// SDL shows it') and not faults('platform/a.cpp', 'puts("without SDL3");') and not faults('engine/a.cpp', 'int vkeys = 0;')


def main():
    self_test()
    if '--self-test' in sys.argv:
        return 0
    files = [p for d in ('engine', 'game', 'screens', 'platform') for p in sorted((ROOT / 'src' / d).rglob('*')) if p.suffix in ('.h', '.cpp') and 'platform/sdl/' not in p.as_posix()]
    found = [f for p in files for f in faults(p.relative_to(ROOT / 'src').as_posix(), p.read_text(encoding='utf-8'))]
    print('\n'.join(found[:40]))
    print(f'layers: {len(files)} files, {len(found)} faults')
    return 1 if found or len(files) < 100 else 0


sys.exit(main())
