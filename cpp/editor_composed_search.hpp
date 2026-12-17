#pragma once
#include "inde/persistence/json.hpp"
#include <glibmm/ustring.h>
namespace inde::editor {
struct ComposedHit {std::string owner,cell,kind,text;};
// Object hits have typed owners, never offsets in the canonical prose buffer.
inline std::vector<ComposedHit> search_objects(const persistence::json::Value &snapshot,const std::string &query,const std::string &scope="all",bool match_case=false) {
  std::vector<ComposedHit> result;if(query.empty())return result;
  const auto normalize=[&](const std::string &s){return match_case?s:Glib::ustring(s).normalize().casefold().raw();};
  const auto needle=normalize(query);
  const auto add=[&](const std::string &owner,const std::string &cell,const std::string &kind,const std::string &body){
    if(result.size()<200&&(scope=="all"||scope==kind)&&normalize(body).find(needle)!=std::string::npos)result.push_back({owner,cell,kind,body});
  };
  for(const auto &b:snapshot.at("blocks").as_array()) {
    const auto id=b.at("id").as_string(),kind=b.at("kind").as_string();
    if(kind=="image"){add(id,"","caption",b.at("caption").as_string());add(id,"","alt",b.at("alt").as_string());}
    else if(kind=="table")for(const auto &c:b.at("cells").as_array())add(id,c.at("id").as_string(),"cell",c.at("text").as_string());
    else if(kind=="result")add(id,"","result",b.at("text").as_string());
    else if(kind=="equation")add(id,"","equation",b.at("source").as_string());
  }return result;
}
} // namespace inde::editor
