#include "object_text_projection.hpp"
#include <iostream>
#include <stdexcept>
#include <chrono>
namespace {
void need(bool ok, const char *why) {
  if (!ok)
    throw std::runtime_error(why);
}
void drain() {
  const auto context = Glib::MainContext::get_default();
  while (context->pending())
    context->iteration(false);
}
} // namespace
int main() try {
  const auto app =
      Gtk::Application::create("io.github.inde.obj01.projection.tests",
                               Gio::Application::Flags::NON_UNIQUE);
  app->register_application();
  auto source = Gtk::TextBuffer::create();
  source->set_text("Olá\nMundo");
  inde::ui::ObjectTextProjection first(source, 0, 3), second(source, 4, 9);
  first.get_buffer()->insert(first.get_buffer()->get_iter_at_offset(1), "ç");
  need(source->get_text() == "Oçlá\nMundo",
       "Unicode input did not reach source");
  drain();
  need(first.get_buffer()->get_text() == "Oçlá", "First viewport lost input");
  need(second.get_buffer()->get_text() == "Mundo",
       "Neighbor viewport moved incorrectly");
  second.get_buffer()->insert(second.get_buffer()->end(), "!");
  need(source->get_text() == "Oçlá\nMundo!",
       "Shifted neighbor edited wrong source range");
  drain();
  auto guard = source->signal_insert().connect(
      [&](const Gtk::TextIter &, const Glib::ustring &text, int) {
        if (text == "?")
          g_signal_stop_emission_by_name(source->gobj(), "insert-text");
      },
      false);
  first.get_buffer()->insert(first.get_buffer()->begin(), "?");
  need(first.get_buffer()->get_text() == "Oçlá" &&
           source->get_text() == "Oçlá\nMundo!",
       "Rejected input diverged from authoritative source");
  source->insert(source->begin(), "Já ");
  first.get_buffer()->insert(first.get_buffer()->begin(), "STALE");
  need(source->get_text() == "Já Oçlá\nMundo!",
       "Stale viewport overwrote newer text");
  drain();
  need(first.get_buffer()->get_text() == "Já Oçlá",
       "External edit did not refresh viewport");
  auto bold = source->create_tag("bold");
  bold->property_weight() = Pango::Weight::BOLD;
  source->apply_tag(bold, source->begin(), source->get_iter_at_offset(2));
  drain();
  need(first.get_buffer()->begin().has_tag(bold),
       "Original formatting tag not shared");
  source->remove_tag(bold, source->begin(), source->end());
  drain();
  need(!first.get_buffer()->begin().has_tag(bold),
       "Formatting removal left a stale tag");
  {
    auto origin=Gtk::TextBuffer::create();origin->set_text("abc\n\ndef");
    inde::ui::ObjectTextProjection kept(origin,0,3), tail(origin,5,8);
    origin->erase(origin->get_iter_at_offset(3),origin->get_iter_at_offset(4));
    kept.set_interval(0,3);tail.set_interval(4,7);
    need(kept.get_buffer()->get_text()=="abc" && tail.get_buffer()->get_text()=="def",
         "Local empty-paragraph deletion lost a surviving viewport");
    origin->insert(origin->get_iter_at_offset(1),"\n");
    kept.set_interval(0,1);tail.set_interval(5,8);
    need(kept.get_buffer()->get_text()=="a" && tail.get_buffer()->get_text()=="def",
         "Canonical split did not reset the retained viewport boundaries");
    kept.get_buffer()->insert(kept.get_buffer()->end(),"!");drain();
    need(origin->get_text()=="a!\nbc\ndef", "Retained viewport edited outside its canonical interval");
  }
  auto hidden = source->create_tag("hidden");
  hidden->property_invisible() = true;
  source->apply_tag(hidden, source->begin(), source->get_iter_at_offset(3));
  drain();
  need(first.get_buffer()->get_text(false) == "Oçlá",
       "Visibility changed source offset mapping");
  need(source->get_text() == "Já Oçlá\nMundo!", "Visibility deleted source");
  first.editable = [] { return false; };
  first.get_buffer()->erase(first.get_buffer()->begin(),
                            first.get_buffer()->end());
  need(source->get_text() == "Já Oçlá\nMundo!",
       "Busy state allowed destructive input");
  first.editable = [] { return true; };
  second.get_buffer()->erase(second.get_buffer()->get_iter_at_offset(5),
                             second.get_buffer()->end());
  need(source->get_text() == "Já Oçlá\nMundo",
       "Viewport erase used wrong character offsets");
  guard.disconnect();
  drain();
  {
    auto selected = Gtk::TextBuffer::create();
    selected->set_text("abc\ndef");
    inde::ui::ObjectTextProjection view(selected, 0, 3);
    int replacements = 0;
    view.replace_selection = [&](const std::string &value) {
      ++replacements;
      Gtk::TextIter a, b;
      need(selected->get_selection_bounds(a, b),
           "Lost cross-paragraph selection");
      const auto at = selected->erase(a, b);
      selected->insert(at, value);
      return true;
    };
    selected->select_range(selected->end(), selected->begin());
    view.prepare_context(0, 0);
    need(selected->get_iter_at_mark(selected->get_insert()).get_offset() == 7 &&
             selected->get_iter_at_mark(selected->get_selection_bound()).get_offset() == 0,
         "Context menu truncated the cross-paragraph selection");
    need(selected->get_text() == "abc\ndef", "Context menu changed the source text");
    view.refresh();
    view.get_buffer()->erase(view.get_buffer()->begin(),
                             view.get_buffer()->end());
    view.get_buffer()->insert(view.get_buffer()->begin(), "a");
    need(view.pending_input(), "Cross-paragraph input was not protected");
    need(selected->get_text() == "abc\ndef",
         "Partial deletion reached source before accepted input completed");
    drain();
    need(selected->get_text() == "a" && replacements == 1 &&
             !view.pending_input(),
         "Cross-paragraph replacement was not one complete edit");
    selected->set_text("abc\ndef");
    view.set_interval(0,3);
    view.replace_selection=[](const std::string &) {return false;};
    selected->select_range(selected->end(),selected->begin());view.refresh();
    view.get_buffer()->erase(view.get_buffer()->begin(),view.get_buffer()->end());
    view.get_buffer()->insert(view.get_buffer()->begin(),"recusado");drain();
    need(selected->get_text()=="abc\ndef" && view.get_buffer()->get_text()=="abc" &&
             !view.pending_input(),
         "Refused replacement left unaccepted local text in the retained viewport");
  }
  {
    auto buffer=Gtk::TextBuffer::create();std::string body;
    for(int i=0;i<80;++i)body+="Lia atravessou a ponte antes do sino. ";
    buffer->set_text(body);
    inde::ui::ObjectTextProjection view(buffer,0,buffer->get_char_count());view.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
    auto large=buffer->create_tag("large-layout");large->property_size_points()=18;buffer->apply_tag(large,buffer->begin(),buffer->end());view.set_paragraph_line_height(1.6f);
    Gtk::Window window;Gtk::ScrolledWindow scroll,host;Gtk::Box sheet(Gtk::Orientation::VERTICAL);host.set_policy(Gtk::PolicyType::NEVER,Gtk::PolicyType::NEVER);host.set_propagate_natural_height(true);host.set_min_content_height(32);host.set_child(view);sheet.append(host);scroll.set_policy(Gtk::PolicyType::NEVER,Gtk::PolicyType::AUTOMATIC);scroll.set_child(sheet);window.set_child(scroll);window.set_default_size(600,360);window.present();
    const auto settle=[&]{const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(600);while(std::chrono::steady_clock::now()<until){drain();g_usleep(10000);}};
    settle();Gdk::Rectangle end;view.get_iter_location(view.get_buffer()->end(),end);need(view.get_height()>=end.get_y()+end.get_height(),"Long paragraph was vertically clipped");const auto wide=view.get_height();
    window.set_default_size(360,360);settle();view.get_iter_location(view.get_buffer()->end(),end);need(view.get_height()>=end.get_y()+end.get_height(),"Reflow clipped the last line");need(view.get_height()>wide,"Narrower layout did not grow the paragraph");
    buffer->insert(buffer->end(),body);view.set_interval(0,buffer->get_char_count());settle();view.get_iter_location(view.get_buffer()->end(),end);need(view.get_height()>=end.get_y()+end.get_height(),"Typing clipped the grown paragraph");need(view.get_vadjustment()->get_value()<1,"Paragraph retained a hidden local scroll");
    window.hide();window.present();settle();view.get_iter_location(view.get_buffer()->end(),end);need(view.get_height()>=end.get_y()+end.get_height(),"Remapping clipped the paragraph");window.hide();host.unset_child();scroll.unset_child();window.unset_child();
  }
  std::cout << "shared text projection: Unicode, guarded edits, stale refusal, "
               "formatting, visibility, busy and neighbor offsets OK\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
