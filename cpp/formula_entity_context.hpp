#pragma once
#include "object_formula.hpp"
#include <filesystem>
#include <memory>
#include <sqlite3.h>
namespace inde::objects::formula {
// UI/runtime context only. Identity lives in NOME(id; alias); names are never
// copied into formula source, authorial history or another project's cache.
class EntityContext {
  std::filesystem::path database_;
  std::string project_,stamp_;
  using Names=std::map<std::pair<std::string,std::string>,std::string>;
  std::shared_ptr<const Names> names_;
  std::string stamp() const {
    std::string result=project_;
    for(const auto &p:{database_,std::filesystem::path(database_.string()+"-wal")}){
      std::error_code ec;const auto time=std::filesystem::last_write_time(p,ec);
      if(!ec)result+=std::to_string(time.time_since_epoch().count())+":"+std::to_string(std::filesystem::file_size(p,ec));
    }return result;
  }
public:
  EntityContext(std::filesystem::path database,std::string project):database_(std::move(database)),project_(std::move(project)){}
  EntityResolver resolver() {
    const auto next=stamp();
    if(!names_||stamp_!=next) {
      sqlite3 *raw{};
      if(sqlite3_open_v2(database_.c_str(),&raw,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOMUTEX,nullptr)!=SQLITE_OK){if(raw)sqlite3_close(raw);return {};}
      const auto db=std::unique_ptr<sqlite3,decltype(&sqlite3_close)>(raw,sqlite3_close);
      sqlite3_busy_timeout(raw,150);
      if(sqlite3_exec(raw,"BEGIN",nullptr,nullptr,nullptr)!=SQLITE_OK)return {};
      auto names=std::make_shared<Names>();
      const auto read=[&](const char *sql,bool owner){
        sqlite3_stmt *q{};if(sqlite3_prepare_v2(raw,sql,-1,&q,nullptr)!=SQLITE_OK)return false;
        const auto query=std::unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)>(q,sqlite3_finalize);
        if(!owner)sqlite3_bind_text(q,1,project_.c_str(),-1,SQLITE_TRANSIENT);
        int rc{};std::size_t count{};
        while((rc=sqlite3_step(q))==SQLITE_ROW){
          const auto text=[&](int i){const auto *s=sqlite3_column_text(q,i);return s?std::string(reinterpret_cast<const char *>(s)):std::string{};};
          if(owner){if(++count!=1||text(0)!=project_)return false;}
          else{if(++count>100000)return false;names->emplace(std::pair{text(0),text(1)},text(2));}
        }return rc==SQLITE_DONE&&(!owner||count==1);
      };
      if(!read("SELECT id FROM projects",true)||!read("SELECT id,'',name FROM entities WHERE project_id=?",false)||!read("SELECT a.entity_id,a.id,a.name FROM entity_aliases a JOIN entities e ON e.id=a.entity_id AND e.project_id=a.project_id WHERE a.project_id=?",false))return {};
      if(sqlite3_exec(raw,"ROLLBACK",nullptr,nullptr,nullptr)!=SQLITE_OK||stamp()!=next)return {};
      names_=std::move(names);stamp_=next;
    }
    return [names=names_](const std::string &entity,const std::string &alias)->std::optional<std::string>{const auto found=names->find({entity,alias});if(found==names->end())return {};return found->second;};
  }
};
} // namespace inde::objects::formula
