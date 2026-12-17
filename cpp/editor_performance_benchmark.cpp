#include "inde/application/project_service.hpp"
#include "inde/application/document_alternatives.hpp"
#include "inde/project/document_state.hpp"
#include "object_composite_pilot.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
using namespace inde;
using V=persistence::json::Value;
template<class F> V measure(const std::string &name,F operation) {
  operation();std::vector<double> times;
  for(int i=0;i<9;++i){const auto start=std::chrono::steady_clock::now();operation();times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());}
  auto sorted=times;std::sort(sorted.begin(),sorted.end());V::Array values;for(auto t:times)values.emplace_back(t);
  return V::Object{{"operation",name},{"samples_ms",values},{"median_ms",sorted[4]},{"max_ms",sorted.back()}};
}
int main(int argc,char **argv){try{
  if(argc!=3 || std::filesystem::exists(argv[2]))throw std::runtime_error("Informe fixture e workspace novo");
  application::ProjectService service;service.open(std::filesystem::path(argv[1])/"fonte.inde");
  const auto documents=service.writing().documents();if(documents.empty())throw std::runtime_error("Fixture sem documento");
  const auto largest=std::max_element(documents.begin(),documents.end(),[](const auto &a,const auto &b){return a.content.size()<b.content.size();});
  const auto d=service.writing().document(largest->id).value();
  objects::pilot::Session session(argv[2],service.current()->manifest().project_id,d,objects::pilot::DocumentBinding::Live);
  const auto check=[&](const project::Document &expected){if(!project::same_document_state(session.current_document(),expected,true))throw std::runtime_error("Snapshot divergente");};
  V::Array results;
  results.push_back(measure("current_document",[&]{check(d);}));
  results.push_back(measure("view",[&]{auto s=session.request(V::Object{{"op","view"}});if(s.at("state").at("paragraphs").as_array().size()!=d.paragraphs.rows.size())throw std::runtime_error("Projeção divergente");}));
  results.push_back(measure("unchanged_sync",[&]{session.synchronize_document(d);}));
  const auto pos=d.paragraphs.rows.at(d.paragraphs.rows.size()/2).start;
  const auto edited=application::paste_leaf_fragment({d,{pos,pos}},pos,pos,{"Teste ",{}},false,{}).document;
  results.push_back(measure("adopt_edit_and_return",[&]{session.synchronize_document(edited);check(edited);session.synchronize_document(d);check(d);}));
  auto renamed=d;renamed.title="Nome alterado sem mudar a prosa";session.synchronize_document(renamed);check(renamed);
  session.synchronize_document(d);check(d);
  // A failed foreign identity must not poison subsequent cached reads.
  auto foreign=d;foreign.id="00000000-0000-4000-8000-000000000001";
  bool rejected=false;try{session.synchronize_document(foreign);}catch(const std::exception &){rejected=true;}
  if(!rejected)throw std::runtime_error("Identidade indevida aceita");
  check(d);
  std::cout<<persistence::json::serialize(V::Object{{"paragraphs",static_cast<std::int64_t>(d.paragraphs.rows.size())},{"measurements",results},{"identity_checks",true}})<<'\n';return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
