"""Apply reviewed changes to a build-local copy; never modify the pinned base."""
import json
from pathlib import Path
import sys
from integrar_narrative_sections import expand as expand_narrative
from integrar_editor_visual import expand as expand_editor_visual
from integrar_editorial_views import expand as expand_editorial
from integrar_editor_semantico import expand as expand_semantic_editor
from integrar_navegacao import expand as expand_navigation
from integrar_layout_paginas import expand as expand_page_layout

from integrar_cartografia import expand as expand_cartography
from integrar_planejamento_visual import expand as expand_visual_planning


def materialize(base, target, performance):
    patches = json.loads(Path(__file__).with_name('base_patches.json').read_text())
    patches['planning'] = json.loads(Path(__file__).with_name('planning_patches.json').read_text())
    changed = []
    for source in sorted(base.rglob('*')):
        if not source.is_file():
            continue
        name = source.relative_to(base).as_posix()
        data = source.read_bytes()
        for group in ('diagnostics', 'planning', 'performance') if performance else ('diagnostics', 'planning'):
            for replacement in patches[group].get(name, []):
                before, after = replacement[:2]
                expected = replacement[2] if len(replacement) == 3 else 1
                old, new = before.encode(), after.encode()
                if data.count(old) != expected:
                    raise RuntimeError(f'Patch requires {expected} exact matches: {group}/{name}: {before[:80]!r}')
                data = data.replace(old, new, expected)
        data = expand_cartography(name, data)
        if name == "CMakeLists.txt" or name.endswith((".cpp", ".hpp")):
            data = expand_page_layout(name, expand_navigation(name, expand_semantic_editor(name, expand_editorial(name, expand_editor_visual(name, expand_narrative(name, expand_visual_planning(name, data.decode()))))))).encode()
        if data != source.read_bytes():
            changed.append(name)
        out = target / name
        out.parent.mkdir(parents=True, exist_ok=True)
        if not out.exists() or out.read_bytes() != data:
            out.write_bytes(data)
    for source in sorted(Path(__file__).with_name('base_additions').rglob('*')):
        if source.is_file():
            name = source.relative_to(Path(__file__).with_name('base_additions')).as_posix()
            if (base / name).exists():
                raise RuntimeError(f'Addition shadows pinned source: {name}')
            out = target / name
            out.parent.mkdir(parents=True, exist_ok=True)
            if not out.exists() or out.read_bytes() != source.read_bytes():
                out.write_bytes(source.read_bytes())
            changed.append(name)
    (target.parent / 'base-transformada.json').write_text(json.dumps({
        'base': str(base), 'performance': performance, 'changed': changed,
    }, ensure_ascii=False, indent=2) + '\n')


if __name__ == '__main__':
    materialize(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), sys.argv[3] == 'ON')
