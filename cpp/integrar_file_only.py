"""Final native UI contract: author projects are always single files."""


def expand(name, text):
    def replace(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise RuntimeError(f"File-only integration changed: {name}: {old[:80]!r}")
        text = text.replace(old, new)

    def method(method_name, next_name, body):
        nonlocal text
        first = text.index("void MainWindow::" + method_name + "(")
        last = text.index("void MainWindow::" + next_name + "(", first)
        text = text[:first] + body + "\n\n" + text[last:]

    if name == "include/inde/ui/main_window.hpp":
        replace("  void create_legacy_project(const std::filesystem::path &, const std::string &);\n  void open_legacy_project(const std::filesystem::path &);",
                "  void choose_directory_import();\n  void choose_import_destination(const std::filesystem::path &);\n  void import_project_directory(const std::filesystem::path &, const std::filesystem::path &);\n  void show_file_recovery();")
    elif name == "src/ui/main_window.cpp":
        method("create_project", "open_project", "void MainWindow::create_project() { choose_project_file(true); }")
        method("open_project", "open_project_at", "void MainWindow::open_project() { choose_project_file(false); }")
        method("open_project_at", "save_project", '''void MainWindow::open_project_at(const std::filesystem::path &path) {
  std::error_code error;
  if(std::filesystem::is_directory(std::filesystem::symlink_status(path,error))) {
    choose_import_destination(path);return;
  }
  open_project_file_at(path,project_file::RecoveryChoice::Ask);
}''')
        method("save_project", "save_project_as", '''void MainWindow::save_project() {
  if(project_file_)start_file_confirmation();
}''')
        method("save_project_as", "close_project", '''void MainWindow::save_project_as() {
  if(project_file_)copy_project_file();
}''')
        replace('  add_action("new-project-file", [this]{choose_project_file(true);});',
                '  add_action("new-project-file", [this]{choose_project_file(true);});\n  add_action("import-project-directory", sigc::mem_fun(*this,&MainWindow::choose_directory_import));\n  add_action("project-file-recovery", sigc::mem_fun(*this,&MainWindow::show_file_recovery));')
        replace('  file->append("Novo arquivo único .inde…", "win.new-project-file");\n  file->append("Abrir arquivo único .inde…", "win.open-project-file");',
                '  file->append("Importar projeto antigo em pasta…", "win.import-project-directory");\n  file->append("Áreas de recuperação…", "win.project-file-recovery");')
        replace('  file->append("Salvar cópia em arquivo único…", "win.copy-project-file");', '')
        # Existing recents may still contain a directory. Expose it explicitly
        # as an import, never reopen it with the native writing service.
        replace('auto *button = Gtk::make_managed<Gtk::Button>(path.stem().string());',
                'std::error_code error;\n    const bool old_directory=std::filesystem::is_directory(std::filesystem::symlink_status(path,error));\n    auto *button = Gtk::make_managed<Gtk::Button>(path.stem().string() + (old_directory ? " — importar pasta antiga" : ""));')
    elif name == "src/ui/main_window_keyboard.cpp":
        replace('  action("open-project-file", "Abrir arquivo único .inde…", "Projeto", "<Control><Alt>o");',
                '  action("open-project-file", "Abrir arquivo único .inde…", "Projeto", "<Control><Alt>o");\n  action("import-project-directory", "Importar projeto antigo em pasta…", "Projeto", "<Control><Alt>i");\n  action("project-file-recovery", "Áreas de recuperação…", "Projeto", "<Control><Alt>r", project);')
    elif name == "src/main.cpp":
        # The former standalone Comic/import shells wrote a directory directly.
        # Their public aliases now enter the same single-file project window.
        replace('if(argc==3 && std::string(argv[1])=="--comic")return run_comic_workspace(application,argv[2]);',
                'if(argc==3 && std::string(argv[1])=="--comic")return application->make_window_and_run<inde::ui::MainWindow>(1,argv,std::optional<std::filesystem::path>(argv[2]));')
        replace('if(argc==3 && (std::string(argv[1])=="--importacao" || std::string(argv[1])=="--importacao-smoke"))return run_import_review(application,argv[2],std::string(argv[1])=="--importacao-smoke");',
                'if(argc==3 && std::string(argv[1])=="--importacao")return application->make_window_and_run<inde::ui::MainWindow>(1,argv,std::optional<std::filesystem::path>(argv[2]));\n    if(argc==3 && std::string(argv[1])=="--importacao-smoke")return run_import_review(application,argv[2],true);')
    return text
