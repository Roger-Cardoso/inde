#include "inde/ui/main_window.hpp"
#include "ui/rendering_policy.hpp"
#include "ui/theme_compatibility.hpp"

#include <gtkmm/application.h>
#include "main_window_smoke.hpp"
#include "service_manager.hpp"
#include <iostream>
#include <filesystem>
#include <optional>

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--verificar-servicos") {
        const auto *resources = g_getenv("INDE_PUBLICACAO_RECURSOS");
        const auto report = inde::services::installation_report(
            resources ? std::filesystem::path(resources)
                      : std::filesystem::current_path());
        std::cout << inde::persistence::json::serialize(report) << '\n';
        return report.at("ready").as_boolean() ? 0 : 1;
    }
    inde::ui::configure_gtk_theme_base();
    inde::ui::configure_rendering_backend();
    auto application = Gtk::Application::create("io.github.inde.publicacao.laboratorio", Gio::Application::Flags::NON_UNIQUE);
    Gtk::Window::set_default_icon_name("inde");
    if(argc==4 && std::string(argv[1])=="--visual-planning-studio")return run_visual_planning_studio(application,argv[2],argv[3]);
    if(argc==3 && std::string(argv[1])=="--integracao-revisao-smoke")return run_review_integration_smoke(application,argv[2]);
    if(argc==3 && std::string(argv[1])=="--comic")return application->make_window_and_run<inde::ui::MainWindow>(1,argv,std::optional<std::filesystem::path>(argv[2]));
    if(argc==3 && std::string(argv[1])=="--importacao")return application->make_window_and_run<inde::ui::MainWindow>(1,argv,std::optional<std::filesystem::path>(argv[2]));
    if(argc==3 && std::string(argv[1])=="--importacao-smoke")return run_import_review(application,argv[2],true);
    if(argc==4 && std::string(argv[1])=="--comic01-smoke")return run_comic_window_smoke(application,argv[2],argv[3]);
    if(argc==4 && std::string(argv[1])=="--pub03b-smoke")return run_imported_window_smoke(application,argv[2],argv[3]);
    if(argc==4 && std::string(argv[1])=="--pub02b-smoke")return run_catalog_window_smoke(application,argv[2],argv[3]);
    if(argc==4 && std::string(argv[1])=="--pub02-smoke")return run_main_window_smoke(application,argv[2],argv[3]);
    if(argc==4 && std::string(argv[1])=="--planejamento-exclusao-smoke")return run_planning_removal_smoke(application,argv[2],argv[3]);
    if(argc==4 && std::string(argv[1])=="--objetos-smoke")return run_object_window_smoke(application,argv[2],argv[3]);
    if(argc==4 && std::string(argv[1])=="--escrita-usabilidade")return run_object_usage_probe(application,argv[2],argv[3]);
    // Routing belongs to the owning window and its focused context. Global
    // win.writing-* accelerators used to edit a hidden document behind forms.
    if(argc==4 && std::string(argv[1])=="--arquivo-usabilidade")return run_object_usage_probe(application,argv[2],argv[3],true);
    std::optional<std::filesystem::path> initial_project;
    if (argc > 1) initial_project = std::filesystem::path(argv[1]);
    const int application_argc = initial_project ? 1 : argc;
    return application->make_window_and_run<inde::ui::MainWindow>(application_argc, argv, initial_project);
}
