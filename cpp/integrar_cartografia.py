"""Join the regional and unified workspaces to the pinned schema 37 base."""


def expand(name, data):
    patches = PATCHES.get(name)
    if patches is None and name != REPOSITORY:
        return data

    def replace(text, old, new, count=1):
        if text.count(old) != count:
            raise RuntimeError(f'Cartografia: integração mudou em {name}: {old!r}')
        return text.replace(old, new)

    text = data.decode()
    for old, new in patches or ():
        text = replace(text, old, new)
    if name == REPOSITORY:
        text = '#include "procedural_store.hpp"\n' + text
        start = text.index('  auto db = open(path);', text.index('SqliteCartographyRepository::planets('))
        end = text.index('\n}\nvoid SqliteCartographyRepository::create', start)
        text = text[:start] + '  return carto::read_all_planets(path);' + text[end:]
        for function, end_marker, insertion, planet, count in TERRAIN_QUERIES:
            start = text.index(insertion, text.index(function)) + len(insertion)
            end = text.index(end_marker, start)
            body = replace(text[start:end], 'db.prepare(', 'prepare(', count)
            prepare = (
                '\n  const auto prepare = [&](const char *sql) {\n'
                f'    return carto::prepare_terrain(db, sql, {planet});\n'
                '  };'
            )
            text = text[:start] + prepare + body + text[end:]
    return text.encode()


REPOSITORY = 'src/persistence/sqlite_cartography_repository.cpp'
PROJECT_OWNER = '  const auto project_id = owner(db);'
TERRAIN_QUERIES = (
    ('read_locks(', '\n} // namespace', 'const std::string &project_id) {', 'planet', 1),
    ('SqliteCartographyRepository::chunks(', '\n}\n', 'SqliteTransaction::Mode::Deferred);', 'planet', 1),
    ('SqliteCartographyRepository::apply_terrain(', '\n}\n', PROJECT_OWNER, 'patch.planet_id', 5),
    ('SqliteCartographyRepository::add_terrain_lock(', '\n}\n', PROJECT_OWNER, 'lock.planet_id', 2),
    ('SqliteCartographyRepository::remove_terrain_lock(', '\n}\n', PROJECT_OWNER, 'lock.planet_id', 1),
)

UI_HEADER = '#include "inde/ui/cartography_workspace.hpp"'
WORKSPACE_HEADER = (UI_HEADER, UI_HEADER + '\n#include "workspace_integration.hpp"')
PATCHES = {
    'src/project/cartography.cpp': (
        ('#include "inde/project/cartography.hpp"',
         '#include "inde/project/cartography.hpp"\n#include "procedural.hpp"'),
        ('p.generator != generator_version ||',
         '(p.generator != generator_version && p.generator != 2 && p.generator != 3) ||'),
        ('GeneratedPlanet generate(Planet planet, std::stop_token stop) {',
         'GeneratedPlanet generate(Planet planet, std::stop_token stop) {\n'
         '  if (planet.generator == 2 || planet.generator == 3)\n'
         '    return carto::generate_quality(std::move(planet), stop);'),
    ),
    'src/persistence/project_database_repository.cpp': (
        ('#include "inde/persistence/project_database_repository.hpp"',
         '#include "inde/persistence/project_database_repository.hpp"\n'
         '#include "cartography_project.hpp"'),
        ('  auto remove_old = database.prepare("DELETE FROM projects WHERE id = ?");',
         '  carto::copy_project_identity(database, old_project_id, manifest.project_id);\n\n'
         '  auto remove_old = database.prepare("DELETE FROM projects WHERE id = ?");'),
    ),
    'src/persistence/project_operation_store.cpp': (
        ('{"cartographic_terrain_locks", "Proteções de terreno"}',
         '{"cartographic_terrain_locks", "Proteções de terreno"},\n'
         '      {"unified_features", "Feições na composição cartográfica"},\n'
         '      {"regional_cartography_features", "Feições na região vetorial"},\n'
         '      {"ecology_bindings", "Vínculos de ecorregiões"}'),
        ('  } else if (table == "cartographic_positions") {',
         '  } else if (table == "unified_features" || table == "regional_cartography_features") {\n'
         '    u.location_table = table;\n'
         '    u.location_id = r["id"];\n'
         '    u.map_id = r["map_id"];\n'
         '    if (table == "unified_features") u.map_id = r["region_id"];\n'
         '    u.name = usage_name(usage_record(db, "entities", r["entity_id"]));\n'
         '    u.guidance = "Consulte a origem e o vínculo desta feição em Mapas.";\n'
         '  } else if (table == "cartographic_positions") {'),
    ),
    'src/ui/cartography_workspace_ui.cpp': (
        WORKSPACE_HEADER,
        ('  update_actions();\n}\n} // namespace inde::ui',
         '  update_actions();\n'
         '  install_cartography_pages(*this, service_, [this](const std::string &id) {\n'
         '    entity_source_.emit(id);\n'
         '  });\n}\n} // namespace inde::ui'),
    ),
    'src/ui/cartography_workspace.cpp': (
        WORKSPACE_HEADER,
        ('void CartographyWorkspace::reveal_removal_use(const project::RemovalUse &use) {',
         'void CartographyWorkspace::reveal_removal_use(const project::RemovalUse &use) {\n'
         '  if (reveal_cartography_use(*this, use)) return;'),
        ('void CartographyWorkspace::reset() {',
         'void CartographyWorkspace::reset() {\n  reset_cartography_pages(*this);'),
        ('void CartographyWorkspace::refresh() {',
         'void CartographyWorkspace::refresh() {\n  if (refresh_cartography_page(*this)) return;'),
        ('    if (project_changed) {\n      reset();',
         '    if (project_changed) {\n      if (!project_path_.empty()) reset();'),
        ('    planets_ = service_.cartography().planets();',
         '    planets_ = service_.cartography().planets();\n'
         '    std::erase_if(planets_, [](const auto &planet) {\n'
         '      return planet.generator != geo::generator_version;\n'
         '    });'),
    ),
    'src/ui/cartography_workspace_locals.cpp': (
        WORKSPACE_HEADER,
        ('void CartographyWorkspace::reveal_entity(const std::string &id) {',
         'void CartographyWorkspace::reveal_entity(const std::string &id) {\n'
         '  if (reveal_cartography_entity(*this, id)) return;'),
    ),
    'src/ui/cartography_workspace_keyboard.cpp': (
        WORKSPACE_HEADER,
        ('get_mapped() && focus_inside(f,*this)',
         'get_mapped() && legacy_cartography_visible(*this) && focus_inside(f,*this)'),
    ),
    'src/ui/main_window_operations.cpp': (
        ('use.location_table == "cartographic_positions"',
         'use.location_table == "cartographic_positions" ||\n'
         '               use.location_table == "regional_cartography_features" ||\n'
         '               use.location_table == "unified_features"'),
    ),
}
