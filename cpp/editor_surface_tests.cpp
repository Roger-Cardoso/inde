#include <editor_surface.hpp>
#include "inde/persistence/json.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>
#include <sys/resource.h>
// Fixed palette for this isolated GTK component test. The real application
// palette and its two themes are exercised by the native integration driver.
namespace inde::ui { bool application_theme_is_dark(){return false;} }
using Clock=std::chrono::steady_clock;
void require(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
void drain(int ms=80){const auto end=Clock::now()+std::chrono::milliseconds(ms);while(Clock::now()<end){while(Glib::MainContext::get_default()->iteration(false)){}std::this_thread::sleep_for(std::chrono::milliseconds(1));}}
graphene_rect_t bounds(Gtk::Widget &w,Gtk::Widget &parent){graphene_rect_t b{};require(gtk_widget_compute_bounds(w.gobj(),parent.gobj(),&b),"Bounds indisponíveis");return b;}
struct Paint {Clock::time_point before;std::vector<double> times;};
int main(int argc,char **argv){try{
  auto app=Gtk::Application::create("io.github.inde.surface.test",Gio::Application::Flags::NON_UNIQUE);
  app->register_application();Gtk::Window window;Gtk::ScrolledWindow scroll;inde::ui::EditorSurface surface;
  window.set_default_size(640,480);scroll.set_child(surface);scroll.set_policy(Gtk::PolicyType::NEVER,Gtk::PolicyType::AUTOMATIC);window.set_child(scroll);
  Gtk::Label a("Alpha"),b("Beta"),c("Gamma");surface.append(a);surface.append(b);surface.append(c);
  inde::editor::Design design;design.ruler=design.guides=false;
  auto properties=inde::editor::defaults();properties["mode"]="free";properties["x"]=120;properties["y"]=80;properties["width"]=90;properties["height"]=80;
  surface.set_design(design,{{&b,properties}});window.present();drain();
  const auto first=bounds(a,surface),second=bounds(b,surface),third=bounds(c,surface);
  require(std::abs(second.origin.x-120)<1 && std::abs(second.origin.y-80)<1,"Posição livre mudou");
  require(std::abs(double(third.origin.y)-double(first.size.height)-surface.get_spacing())<1,"Objeto livre ocupou o fluxo");
  properties["x"]=220;surface.preview(b,properties);properties["x"]=330;drain();
  require(std::abs(bounds(b,surface).origin.x-220)<1,"Prévia não preservou seu valor independente");
  require(std::abs(bounds(c,surface).origin.y-third.origin.y)<1,"Prévia deslocou texto em fluxo");
  surface.set_design(design,{});drain();
  require(bounds(c,surface).origin.y>bounds(b,surface).origin.y,"Restaurar fluxo falhou");
  surface.set_spacing(0);drain();require(std::abs(bounds(b,surface).origin.y-bounds(a,surface).size.height)<1,"Espaçamento não atualizou layout");
  surface.set_spacing(0);drain();require(std::abs(bounds(b,surface).origin.y-bounds(a,surface).size.height)<1,"Reaplicar espaçamento alterou geometria");
  std::cout<<"PASS surface: free position, flow, immutable preview, cancel and spacing\n";
  if(argc==3 && std::string(argv[1])=="--benchmark") {
    const int count=std::stoi(argv[2]);require(count>=10 && count<=10000,"Quantidade inválida");
    surface.remove(a);surface.remove(b);surface.remove(c);
    for(int i=0;i<count;++i)surface.append(*Gtk::make_managed<Gtk::Label>("Linha sintética de medição da superfície nativa"));
    surface.set_spacing(2);surface.set_design(design,{});drain(150);
    const auto clock=surface.get_frame_clock();require(bool(clock),"Frame clock indisponível");Paint paint;
    const auto before=g_signal_connect(clock->gobj(),"before-paint",G_CALLBACK(+[](GdkFrameClock *,gpointer data){static_cast<Paint *>(data)->before=Clock::now();}),&paint);
    const auto after=g_signal_connect(clock->gobj(),"after-paint",G_CALLBACK(+[](GdkFrameClock *,gpointer data){auto &p=*static_cast<Paint *>(data);p.times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-p.before).count());}),&paint);
    for(int i=0;i<10;++i){const auto size=paint.times.size();surface.queue_draw();const auto limit=Clock::now()+std::chrono::seconds(5);while(paint.times.size()==size && Clock::now()<limit)drain(2);require(paint.times.size()>size,"Frame não entregue");}
    g_signal_handler_disconnect(clock->gobj(),before);g_signal_handler_disconnect(clock->gobj(),after);
    paint.times.erase(paint.times.begin());auto sorted=paint.times;std::sort(sorted.begin(),sorted.end());
    using V=inde::persistence::json::Value;V::Array samples;for(auto t:paint.times)samples.emplace_back(t);
    rusage usage{};getrusage(RUSAGE_SELF,&usage);
    std::cout<<inde::persistence::json::serialize(V::Object{{"paragraph_widgets",count},{"samples_ms",samples},{"median_frame_ms",sorted[sorted.size()/2]},{"max_frame_ms",sorted.back()},{"max_rss_kib",static_cast<std::int64_t>(usage.ru_maxrss)}})<<'\n';
  }
  window.close();drain(10);return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
