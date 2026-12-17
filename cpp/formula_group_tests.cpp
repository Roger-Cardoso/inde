#include "object_formula_cards.hpp"
#include "object_formula.hpp"
#include "inde/project/manifest.hpp"
#include <iostream>
#include <stdexcept>
using namespace inde;
using V=persistence::json::Value;using O=V::Object;using A=V::Array;
int main() try {
  int checks{};const auto need=[&](bool v){if(!v)throw std::runtime_error("Condição agrupada divergiu");++checks;};
  for(const auto mode:{"all","any"})for(const auto input:{"16","25"}) {
    V model=O{{"version",3},{"title","Grupo"},{"variable","Entrada"},{"label","Preço"},{"type","number"},
      {"entry",O{{"kind","literal"},{"value",input}}},
      {"rules",A{O{{"match",mode},{"conditions",A{O{{"op","gt"},{"value","15"}},O{{"op","lt"},{"value","20"}}}},{"text","aceita"}}}},
      {"otherwise","fora"}};
    const auto source=objects::formula::cards::compile(model);
    const auto recognized=objects::formula::cards::recognize(source);need(recognized.has_value());
    need(persistence::json::serialize(*recognized)==persistence::json::serialize(model));
    objects::formula::Record record;record.id=project::new_uuid();record.name="Grupo";record.source=source;record.advanced=true;
    const auto result=objects::formula::evaluate({record}).at(record.id);need(result.valid);
    need(result.display==(std::string(mode)=="all"&&std::string(input)=="25"?"fora":"aceita"));
  }
  V text=O{{"version",3},{"title","Texto"},{"variable","Entrada"},{"label","Atitude"},{"type","text"},
    {"entry",O{{"kind","literal"},{"value","Lia chegou"}}},
    {"rules",A{O{{"match","all"},{"conditions",A{O{{"op","starts"},{"value","Lia"}},O{{"op","contains"},{"value","chegou"}}}},{"text","presente"}}}},
    {"otherwise","ausente"}};
  const auto source=objects::formula::cards::compile(text);need(objects::formula::cards::recognize(source).has_value());
  objects::formula::Record r;r.id=project::new_uuid();r.name="Texto";r.source=source;r.advanced=true;
  need(objects::formula::evaluate({r}).at(r.id).display=="presente");
  auto invalid=text.as_object();auto rule=invalid.at("rules").as_array().front().as_object();rule["conditions"]=A{};invalid["rules"]=A{rule};
  bool refused=false;try{(void)objects::formula::cards::compile(invalid);}catch(...){refused=true;}need(refused);
  need(!objects::formula::cards::recognize(source+" + inesperado"));
  std::cout<<checks<<" verificações de grupos Todas/Alguma e roundtrip aprovadas\n";return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
