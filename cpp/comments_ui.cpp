#include "page_layout.hpp"
#include "comments_ui.hpp"
#include "service_credentials.hpp"
#include <algorithm>
#include <ctime>
#include <set>

namespace inde::ui {
namespace {
using V = comments::V;
std::string text(const V &item, const char *key) {
  return item.at(key).is_null() ? "" : item.at(key).as_string();
}
bool flag(const V &item, const char *key) {
  const auto &v = item.at(key);
  if (v.is_null())
    return false;
  if (auto *n = std::get_if<std::int64_t>(&v.storage()))
    return *n != 0;
  return v.as_boolean();
}
std::string state_label(const std::string &s) {
  if (s == "approved")
    return "Aprovado";
  if (s == "hidden")
    return "Oculto";
  return "Pendente";
}
void wrap(Gtk::Label &l) {
  l.set_xalign(0);
  l.set_wrap(true);
  l.set_max_width_chars(95);
}
std::string date(std::int64_t ms) {
  const auto seconds = static_cast<std::time_t>(ms / 1000);
  std::tm local{};
  localtime_r(&seconds, &local);
  char b[64]{};
  std::strftime(b, sizeof(b), "%d/%m/%Y %H:%M %Z", &local);
  return b;
}
} // namespace
CommentsPanel::CommentsPanel() : Gtk::Box(Gtk::Orientation::VERTICAL, 8) {
  for (auto *l : {&endpoint_, &status_, &note_, &confirmation_text_})
    wrap(*l);
  append(endpoint_);
  note_.set_text("Comentários chegam como pendentes. Os nomes dos visitantes "
                 "são informados por eles. A credencial privada fica nesta "
                 "sessão e não entra no Projeto ou no pacote do Site.");
  append(note_);
  credential_.set_text(comments::default_credential().string());
  credential_.set_hexpand(true);
  credential_.set_name("comments-credential-path");
  credential_.set_tooltip_text("Arquivo privado da credencial deste serviço");
  access_.append(credential_);
  access_.append(credential_file_);
  access_.append(connect_);
  append(access_);
  for (const auto &[id, label] :
       std::vector<std::pair<std::string, std::string>>{
           {"pending", "Pendentes"},
           {"approved", "Aprovados"},
           {"hidden", "Ocultos"},
           {"all", "Todos"}})
    status_filter_.append(id, label);
  status_filter_.set_active_id("pending");
  status_filter_.set_name("comments-status-filter");
  topic_.append("", "Todas as discussões");
  topic_.set_active(0);
  topic_.set_name("comments-topic");
  topic_.set_hexpand(true);
  search_.set_placeholder_text("Buscar nome ou texto");
  search_.set_max_length(100);
  search_.set_name("comments-search");
  search_.set_hexpand(true);
  filters_.append(status_filter_);
  filters_.append(topic_);
  filters_.append(search_);
  filters_.append(refresh_);
  append(filters_);
  list_scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  list_scroll_.set_min_content_height(140);
  list_scroll_.set_vexpand(true);
  list_scroll_.set_child(rows_);
  append(list_scroll_);
  detail_.set_editable(false);
  detail_.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
  detail_.set_name("comments-detail");
  detail_scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  detail_scroll_.set_min_content_height(160);
  detail_scroll_.set_child(detail_);
  append(detail_scroll_);
  auto *commands = Gtk::make_managed<Gtk::FlowBox>();
  commands->set_selection_mode(Gtk::SelectionMode::NONE);
  commands->set_column_spacing(6);
  commands->set_row_spacing(4);
  for (auto *b :
       {&approve_, &hide_, &pending_, &spoiler_, &remove_, &export_, &more_})
    commands->append(*b);
  append(*commands);
  append(status_);
  append(confirmation_text_);
  confirmation_buttons_.append(yes_);
  confirmation_buttons_.append(no_);
  append(confirmation_buttons_);
  confirmation_text_.set_visible(false);
  confirmation_buttons_.set_visible(false);
  dispatch_ =
      dispatcher_.connect(sigc::mem_fun(*this, &CommentsPanel::finished));
  connect_.signal_clicked().connect(
      sigc::mem_fun(*this, &CommentsPanel::connect_service));
  credential_file_.signal_clicked().connect([this] { choose(false); });
  export_.signal_clicked().connect([this] { choose(true); });
  refresh_.signal_clicked().connect([this] { refresh(); });
  search_.signal_activate().connect([this] {
    Glib::signal_idle().connect_once(sigc::track_object(
        [this] {
          if (refresh_.get_sensitive())
            refresh_.grab_focus();
          refresh();
        },
        *this));
  });
  const auto invalidate_cursor = [this] {
    has_next_ = false;
    more_.set_sensitive(false);
  };
  status_filter_.signal_changed().connect(invalidate_cursor);
  topic_.signal_changed().connect(invalidate_cursor);
  search_.signal_changed().connect(invalidate_cursor);
  more_.signal_clicked().connect([this] { refresh(true); });
  approve_.signal_clicked().connect([this] { decide("approved"); });
  hide_.signal_clicked().connect([this] { decide("hidden"); });
  pending_.signal_clicked().connect([this] { decide("pending"); });
  spoiler_.signal_clicked().connect(
      sigc::mem_fun(*this, &CommentsPanel::mark_spoiler));
  remove_.signal_clicked().connect(
      sigc::mem_fun(*this, &CommentsPanel::remove));
  yes_.signal_clicked().connect([this] {
    auto fn = std::move(confirmation_);
    confirmation_text_.set_visible(false);
    confirmation_buttons_.set_visible(false);
    actions();
    if (fn)
      fn();
  });
  no_.signal_clicked().connect([this] {
    confirmation_ = {};
    confirmation_text_.set_visible(false);
    confirmation_buttons_.set_visible(false);
    status_.set_text("Exclusão cancelada.");
    actions();
  });
  layout::bound_choice(topic_,24);
  layout::wrap_toolbar(access_,"native-comments-access");
  layout::wrap_toolbar(filters_,"native-comments-filters");
  actions();
}
CommentsPanel::~CommentsPanel() {
  dispatch_.disconnect();
  if (worker_.joinable())
    worker_.join();
}
void CommentsPanel::configure(const std::string &api, const std::string &site,
                              const std::filesystem::path &project,
                              const std::filesystem::path &credential) {
  if (busy())
    throw std::runtime_error(
        "Conclua a operação de comentários antes de trocar de Site.");
  api_ = api;
  site_ = site;
  project_ = project;
  credential_.set_text((credential.empty() ? services::resolve_credential(api) : credential).string());
  client_.reset();
  selected_.reset();
  items_.clear();
  known_topics_.clear();
  has_next_ = false;
  while (auto *child = rows_.get_first_child())
    rows_.remove(*child);
  detail_.get_buffer()->set_text("");
  endpoint_.set_text(
      api.empty()
          ? "Configure a origem do serviço na aba Site antes de conectar."
          : "Moderação de " + site + " · " + api);
  status_.set_text(
      "Escolha a credencial privada correspondente e conecte à moderação.");
  actions();
}
void CommentsPanel::actions() {
  const bool idle = !busy();
  access_.set_sensitive(idle);
  filters_.set_sensitive(idle && bool(client_));
  for (auto *b : {&approve_, &hide_, &pending_, &spoiler_, &remove_})
    b->set_sensitive(idle && bool(selected_) && bool(client_));
  more_.set_sensitive(idle && client_ && has_next_);
  export_.set_sensitive(idle && bool(client_));
  connect_.set_sensitive(idle && !api_.empty() && !site_.empty());
  rows_.set_sensitive(idle);
}
void CommentsPanel::execute(std::function<V()> task,
                            std::function<void(V)> done) {
  if (busy())
    return;
  if (worker_.joinable())
    worker_.join();
  busy_ = true;
  completed_ = std::move(done);
  status_.set_text("Consultando o serviço…");
  actions();
  worker_ = std::thread([this, task = std::move(task)] {
    try {
      auto result = task();
      {
        std::lock_guard lock(mutex_);
        result_ = std::move(result);
        error_.clear();
      }
    } catch (const std::exception &e) {
      std::lock_guard lock(mutex_);
      result_.reset();
      error_ = e.what();
    }
    dispatcher_.emit();
  });
}
void CommentsPanel::finished() {
  if (worker_.joinable())
    worker_.join();
  std::optional<V> result;
  std::string error;
  {
    std::lock_guard lock(mutex_);
    result = std::move(result_);
    error = std::move(error_);
  }
  busy_ = false;
  auto done = std::move(completed_);
  actions();
  if (!error.empty()) {
    status_.set_text(error);
    return;
  }
  try {
    if (done && result)
      done(std::move(*result));
  } catch (const std::exception &e) {
    status_.set_text(e.what());
  }
  actions();
}
void CommentsPanel::connect_service() {
  try {
    auto client = std::make_shared<comments::Client>(
        api_, site_, credential_.get_text().raw());
    execute(
        [client] {
          client->health();
          return V::Object{{"topics", client->topics()},
                           {"page", client->page("pending")}};
        },
        [this, client](V data) {
          client_ = client;
          status_filter_.set_active_id("pending");
          topic_.remove_all();
          topic_.append("", "Todas as discussões");
          known_topics_.clear();
          for (const auto &t : data.at("topics").at("items").as_array())
            if (known_topics_.insert(text(t, "thread_id")).second)
              topic_.append(text(t, "thread_id"), text(t, "title"));
          topic_.set_active(0);
          search_.set_text("");
          show_page(data.at("page"), false);
        });
  } catch (const std::exception &e) {
    status_.set_text(e.what());
  }
}
void CommentsPanel::refresh(bool more) {
  if (!client_ || busy())
    return;
  auto client = client_;
  const auto status = status_filter_.get_active_id().raw(),
             search = search_.get_text().raw(),
             topic = topic_.get_active_id().raw();
  const auto after = more ? next_ : 0;
  execute([client, status, search, topic,
           after] { return client->page(status, after, search, topic); },
          [this, more](V data) { show_page(data, more); });
}
void CommentsPanel::show_page(const V &data, bool more) {
  if (!more)
    items_.clear();
  for (const auto &item : data.at("items").as_array())
    items_.push_back(item);
  has_next_ = !data.at("next").is_null();
  next_ = has_next_ ? data.at("next").as_integer() : 0;
  selected_.reset();
  detail_.get_buffer()->set_text("");
  while (auto *child = rows_.get_first_child())
    rows_.remove(*child);
  for (const auto &item : items_) {
    if (known_topics_.insert(text(item, "thread_id")).second)
      topic_.append(text(item, "thread_id"), text(item, "title").empty()
                                                 ? "Fora do catálogo atual"
                                                 : text(item, "title"));
    auto *b = Gtk::make_managed<Gtk::Button>();
    auto *label = Gtk::make_managed<Gtk::Label>(
        (text(item, "title").empty() ? "Fora do catálogo atual"
                                     : text(item, "title")) +
        " · " + text(item, "author") + " · " +
        state_label(text(item, "status")));
    wrap(*label);
    b->set_child(*label);
    b->set_name("comments-item-" + text(item, "id"));
    b->signal_clicked().connect([this, item] { select(item); });
    rows_.append(*b);
  }
  status_.set_text(
      std::to_string(items_.size()) +
      " comentário(s) carregado(s). Selecione uma mensagem para decidir.");
  actions();
}
void CommentsPanel::select(const V &item) {
  selected_ = item;
  detail_.get_buffer()->set_text(
      "Nome informado: " + text(item, "author") +
      "\nEstado: " + state_label(text(item, "status")) +
      "\nData: " + date(item.at("created_at").as_integer()) +
      "\nSpoiler: " + (flag(item, "spoiler") ? "sim" : "não") +
      (flag(item, "parent_spoiler")
           ? " · resposta protegida pelo comentário original"
           : "") +
      "\nPágina: " +
      (text(item, "title").empty() ? "Fora do catálogo atual"
                                   : text(item, "title")) +
      "\n" +
      (text(item, "parent_id").empty() ? "Comentário principal"
                                       : "Resposta a outro comentário") +
      "\n\n" + text(item, "body"));
  actions();
}
void CommentsPanel::decide(const std::string &status) {
  if (!client_ || !selected_ || busy())
    return;
  auto client = client_;
  const auto item = *selected_;
  execute([client, item, status] { return client->decide(item, status); },
          [this](V) { refresh(); });
}
void CommentsPanel::mark_spoiler() {
  if (!client_ || !selected_ || busy())
    return;
  auto client = client_;
  const auto item = *selected_;
  execute(
      [client, item] { return client->spoiler(item, !flag(item, "spoiler")); },
      [this](V) { refresh(); });
}
void CommentsPanel::remove() {
  if (!client_ || !selected_ || busy())
    return;
  auto client = client_;
  const auto item = *selected_;
  confirmation_text_.set_text("Excluir definitivamente a mensagem de " +
                              text(item, "author") +
                              " e todas as suas respostas? A cópia privada "
                              "pode ser exportada antes desta decisão.");
  confirmation_ = [this, client, item] {
    execute([client, item] { return client->erase(item); },
            [this](V) { refresh(); });
  };
  confirmation_text_.set_visible(true);
  confirmation_buttons_.set_visible(true);
  actions();
}
void CommentsPanel::choose(bool exporting) {
  if (busy())
    return;
  auto *owner = dynamic_cast<Gtk::Window *>(get_root());
  if (!owner) {
    status_.set_text(
        "A janela do Studio não está disponível para o seletor privado.");
    return;
  }
  status_.set_text("Preparando o seletor privado…");
  picker_ = Gtk::FileChooserNative::create(
      exporting ? "Exportar comentários privados"
                : "Escolher credencial privada",
      *owner,
      exporting ? Gtk::FileChooser::Action::SAVE
                : Gtk::FileChooser::Action::OPEN,
      exporting ? "Exportar cópia" : "Carregar credencial", "Cancelar");
  picker_->set_modal(true);
  if (exporting)
    picker_->set_current_name("comentarios-privados.json");
  picker_->signal_response().connect(sigc::track_object(
      [this, exporting](int response) {
        auto picker = std::exchange(picker_, {});
        actions();
        Glib::signal_idle().connect_once(sigc::track_object(
            [this, exporting] {
              auto &button = exporting ? export_ : credential_file_;
              if (button.get_mapped() && button.get_sensitive())
                button.grab_focus();
            },
            *this));
        if (response != Gtk::ResponseType::ACCEPT)
          return;
        try {
          auto file = picker->get_file();
          if (!file || !file->is_native())
            throw std::runtime_error("Escolha um arquivo local.");
          const std::filesystem::path path = file->get_path();
          if (!exporting) {
            credential_.set_text(path.string());
            status_.set_text("Caminho selecionado. Conecte para carregar a "
                             "credencial somente nesta sessão.");
            return;
          }
          if (!project_.empty()) {
            const auto relative =
                std::filesystem::weakly_canonical(path).lexically_relative(
                    std::filesystem::weakly_canonical(project_));
            if (!relative.empty() && *relative.begin() != "..")
              throw std::runtime_error(
                  "Guarde a cópia privada fora do Projeto e da saída pública.");
          }
          auto client = client_;
          execute(
              [client, path] {
                client->export_private(path);
                return V::Object{{"ok", true}};
              },
              [this](V) {
                status_.set_text(
                    "Cópia privada exportada com permissão restrita.");
                if (export_.get_mapped() && export_.get_sensitive())
                  export_.grab_focus();
              });
        } catch (const std::exception &e) {
          status_.set_text(e.what());
        }
      },
      *this));
  picker_->show();
  actions();
}
} // namespace inde::ui
