#include "editor_composed_search.hpp"
#include <iostream>
using V=inde::persistence::json::Value;using O=V::Object;using A=V::Array;
int main() try {
 int checks{};const auto need=[&](bool b){if(!b)throw std::runtime_error("Busca composta divergiu");++checks;};
 V output=O{{"blocks",A{O{{"id","prose"},{"kind","text"},{"start",0},{"end",40}},O{{"id","table"},{"kind","table"},{"cells",A{O{{"id","cell-id"},{"text","Lia chegou"}}}}},O{{"id","figure"},{"kind","image"},{"caption","A ponte de LIA"},{"alt","Ponte"}},O{{"id","formula"},{"kind","result"},{"text","Lia voltou"}},O{{"id","math"},{"kind","equation"},{"source","x = Lia"}}}}};
 const auto all=inde::editor::search_objects(output,"lia");need(all.size()==4);need(all.front().owner=="table"&&all.front().cell=="cell-id");need(inde::editor::search_objects(output,"Lia","result").size()==1);need(inde::editor::search_objects(output,"Lia","all",true).size()==3);need(inde::editor::search_objects(output,"Lia","caption").size()==1);need(inde::editor::search_objects(output,"Ponte","alt").size()==1);need(inde::editor::search_objects(output,"").empty());need(inde::editor::search_objects(output,"ausente").empty());
 std::cout<<checks<<" verificações de escopo e alvos tipados aprovadas\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
