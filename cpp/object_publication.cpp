#include "object_publication.hpp"
#include "literary_projection.hpp"
#include "object_math_native.hpp"
#include "object_table_design.hpp"
#include "editor_design.hpp"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <glib.h>
#include <regex>
#include <set>
namespace inde::publication::literary {
namespace {
void require(bool value, const char *message = "Composição pública inválida.") {
  if (!value) throw std::runtime_error(message);
}
const std::string &text(const V &v, const char *key) { return v.at(key).as_string(); }
double numeric(const V &v, double low, double high) {
  const auto *d = std::get_if<double>(&v.storage());
  const auto n = d ? *d : static_cast<double>(v.as_integer());
  require(std::isfinite(n) && n >= low && n <= high); return n;
}
std::string number(const V &v, double low, double high) {
  char buffer[64];
  const auto converted=std::to_chars(buffer,buffer+sizeof(buffer),numeric(v,low,high),std::chars_format::fixed,6);
  require(converted.ec==std::errc{});return {buffer,converted.ptr};
}
std::string choice(const std::string &v, std::initializer_list<const char *> allowed) {
  require(std::any_of(allowed.begin(), allowed.end(), [&](const auto *s) { return v == s; })); return v;
}
std::string lines(const std::string &v) {
  auto out = escape_html(v);
  for (std::size_t at = 0; (at = out.find('\n', at)) != out.npos; at += 4) out.replace(at, 1, "<br>");
  return out;
}
std::vector<std::string> ids(const V &v) {
  std::vector<std::string> out;
  for (const auto &id : v.as_array()) {
    const auto &s = id.as_string();
    require(std::regex_match(s, std::regex("[A-Za-z0-9][A-Za-z0-9_/-]{0,511}")));
    out.push_back(s);
  }
  return out;
}
std::string image_data(const std::string &data, const std::string &expected) {
  require(!data.empty() && data.size() <= 12 * 1024 * 1024);
  gsize size{}; auto *bytes = g_base64_decode(data.c_str(), &size);
  auto *encoded = g_base64_encode(bytes, size);
  auto *digest = g_compute_checksum_for_data(G_CHECKSUM_SHA256, bytes, size);
  const unsigned char png[]{137, 80, 78, 71, 13, 10, 26, 10};
  const bool valid = size >= 8 && std::equal(std::begin(png), std::end(png), bytes) &&
                     data == encoded && expected == digest;
  g_free(encoded); g_free(digest); g_free(bytes);
  require(valid, "A imagem publicada diverge do recurso conferido.");
  return "data:image/png;base64," + data;
}
std::pair<std::string,std::string> table(const V &block) {
  const auto rows = ids(block.at("row_ids")), columns = ids(block.at("column_ids"));
  require(!rows.empty() && rows.size() <= 64 && !columns.empty() && columns.size() <= 32);
  std::set<std::string> cells;
  std::map<std::pair<std::string,std::string>, const V *> values;
  for (const auto &cell : block.at("cells").as_array()) {
    require(cells.insert(text(cell,"id")).second);
    require(values.emplace(std::pair{text(cell,"row"),text(cell,"column")}, &cell).second);
  }
  require(values.size() == rows.size() * columns.size());
  const auto &style = block.at("appearance");
  objects::pilot::table_design::validate(style, rows, columns, cells);
  const auto &kind = text(style,"border_kind");
  const auto border = number(style.at("border_width"),0,4)+"px "+text(style,"border_style")+" "+text(style,"border_color");
  const auto font = text(style,"font") == "serif" ? "serif" : text(style,"font") == "mono" ? "monospace" : "sans-serif";
  std::string html = "<div class=\"inde-table-scroll\"><table style=\"border-collapse:collapse;width:100%;font-family:" + std::string(font) +
      ";font-size:"+number(style.at("font_size"),10,32)+"px;line-height:"+number(style.at("line_height"),1,2.2)+
      ";color:"+text(style,"text_color")+";background:"+text(style,"fill_color")+
      (kind == "outer" ? ";border:"+border : "")+"\">";
  std::string plain = text(block,"title") + " ";
  if (style.at("show_title").as_boolean())
    html += std::string("<caption style=\"caption-side:")+text(style,"caption_side")+";text-align:"+text(style,"caption_align")+"\">"+lines(text(block,"title"))+"</caption>";
  html += "<colgroup>";
  for (std::size_t c=0;c<columns.size();++c) {
    const auto &weights=style.at("column_weights").as_array();
    html += weights.empty() ? "<col>" : "<col style=\"width:"+number(weights[c],0,100)+"%\">";
  }
  html += "</colgroup>";
  for (std::size_t r=0;r<rows.size();++r) {
    const bool header = r==0 && block.at("header").as_boolean();
    html += header ? "<thead>" : r==(block.at("header").as_boolean()?1U:0U) ? "<tbody>" : "";
    html += "<tr>";
    for (const auto &column : columns) {
      const auto *cell=values.at({rows[r],column}); const auto id=text(*cell,"id");
      const auto &overrides=style.at("cells").as_object();
      const auto override=overrides.contains(id) ? overrides.at(id).as_object() : O{};
      const auto color=[&](const char *key,const std::string &fallback){return override.contains(key)?override.at(key).as_string():fallback;};
      const auto flag=[&](const char *key,bool fallback){return override.contains(key)?override.at(key).as_boolean():fallback;};
      auto css="padding:"+number(style.at("padding_y"),0,32)+"px "+number(style.at("padding_x"),0,32)+"px;";
      css += "color:"+color("color",text(style,header?"header_text":"text_color"))+";background:"+
          color("fill",text(style,header?"header_fill":style.at("zebra").as_boolean() && r%2 ? "band_fill":"fill_color"))+";";
      css += "text-align:"+color("align","left")+";vertical-align:"+color("vertical",text(style,"cell_vertical"))+";";
      css += std::string("font-weight:")+(flag("bold",header && style.at("header_bold").as_boolean())?"bold":"normal")+";font-style:"+(flag("italic",false)?"italic":"normal")+";";
      const auto &heights=style.at("row_heights").as_object();
      css += "height:"+number(heights.contains(rows[r])?heights.at(rows[r]):style.at("min_row_height"),24,480)+"px;";
      if (kind=="grid") css+="border:"+border+";";
      else if(kind=="horizontal") css+="border-bottom:"+border+";";
      const std::string tag=header?"th":"td";
      html+="<"+tag+(header?" scope=\"col\"":"")+" style=\""+css+"\">"+lines(text(*cell,"text"))+"</"+tag+">";
      plain+=text(*cell,"text")+" ";
    }
    html+="</tr>";
    if(header) html+="</thead>";
  }
  if(rows.size()>1 || !block.at("header").as_boolean()) html+="</tbody>";
  return {html+"</table></div>",plain};
}
}
std::pair<std::string, std::string> render_objects(
    const V &composition, const std::function<std::string(std::size_t,std::size_t)> &paragraph) {
  const auto version=composition.at("version").as_integer();
  require(text(composition,"protocol")=="inde.web.objects" && (version==1 || version==2));
  const auto design=version==2?editor::decode(composition.at("design")):editor::Design{};
  std::map<std::string,const V *> blocks;
  for(const auto &block:composition.at("blocks").as_array()) require(blocks.emplace(text(block,"id"),&block).second);
  const auto author=ids(composition.at("author_order")),visual=ids(composition.at("visual_order"));
  require(!author.empty() && author.size()<=10512 && blocks.size()==author.size());
  const std::set<std::string> expected(author.begin(),author.end()), seen(visual.begin(),visual.end());
  require(expected.size()==author.size() && seen==expected && seen.size()==visual.size());
  for(const auto &id:author) require(blocks.contains(id));
  struct Position {int row{}, column{1}, span{1000}; double gap{};};
  std::map<std::string,Position> positions;
  std::map<std::string,const V *> pairs; std::set<std::string> paired;
  for(const auto &row:composition.at("rows").as_array()) {
    const auto children=ids(row.at("children"));require(children.size()==2);
    auto at=std::find(visual.begin(),visual.end(),children[0]);
    require(at!=visual.end() && std::next(at)!=visual.end() && *std::next(at)==children[1]);
    require(paired.insert(children[0]).second && paired.insert(children[1]).second);
    require(std::abs(numeric(row.at("first"),.05,.95)+numeric(row.at("second"),.05,.95)-1)<1e-6);
    pairs.emplace(children[0],&row);
  }
  int row=0;
  for(std::size_t i=0;i<visual.size();++i) {
    ++row;
    if(pairs.contains(visual[i])) {
      const auto &pair=*pairs.at(visual[i]);
      const auto split=static_cast<int>(std::round(numeric(pair.at("first"),.05,.95)*1000));
      const auto gap=numeric(pair.at("gap"),0,200);
      positions.emplace(visual[i],Position{row,1,split,gap/2});
      positions.emplace(visual[++i],Position{row,split+1,1000-split,gap/2});
    } else positions.emplace(visual[i],Position{row});
  }
  std::string html="<div class=\"inde-composition\">",plain;
  for(std::size_t i=0;i<author.size();++i) {
    const auto &id=author[i];const auto &block=*blocks.at(id);const auto &kind=text(block,"kind");
    const auto &p=positions.at(id);
    const auto properties=editor::resolve(design,id);
    if(!editor::flag(properties,"include_output"))continue;
    html+=std::string("<div class=\"inde-object\" data-object-id=\"")+escape_html(id)+"\" data-object-kind=\""+escape_html(kind)+
        "\" style=\"--inde-reading-order:"+std::to_string(i)+";grid-row:"+std::to_string(p.row)+";grid-column:"+
        std::to_string(p.column)+" / span "+std::to_string(p.span)+";padding-inline-"+(p.column==1?"end":"start")+":"+number(V(p.gap),0,200)+"px\">";
    const auto &styles=composition.at("presentation").as_object();
    std::string style;
    if(styles.contains(id)) {
      const auto &s=styles.at(id);
      const auto align=choice(text(s,"horizontal"),{"start","center","end"});
      const auto vertical=choice(text(s,"vertical"),{"start","center","end"});
      style="width:"+number(s.at("width"),5,100)+"%;text-align:"+choice(text(s,"text_align"),{"left","center","right","justify"})+
          ";margin-inline:"+(align=="center"?"auto":align=="end"?"auto 0":"0 auto")+";align-self:"+vertical+";";
    }
    if(version==2){
      const auto n=[&](const char *key){return number(properties.at(key),-100000,100000);};
      style+=editor::css(properties)+"box-sizing:border-box;";
      style+="margin-top:"+n("p_before")+"px;margin-bottom:"+n("p_after")+"px;padding-left:"+n("p_indent_left")+"px;padding-right:"+n("p_indent_right")+"px;text-indent:"+n("p_first_line")+"px;line-height:"+n("p_line")+";tab-size:"+n("p_tab")+"px;";
      if(editor::text(properties,"p_align")!="inherit")style+="text-align:"+editor::text(properties,"p_align")+";";
      if(editor::number(properties,"width")>0)style+="width:"+n("width")+"px;max-width:100%;";
      if(editor::number(properties,"height")>0)style+="min-height:"+n("height")+"px;";
      if(editor::flag(properties,"page_before"))style+="break-before:page;";
      if(editor::flag(properties,"keep_lines"))style+="break-inside:avoid;";
      if(editor::flag(properties,"keep_next"))style+="break-after:avoid;";
      style+=editor::flag(properties,"widow_orphan")?"orphans:2;widows:2;":"orphans:1;widows:1;";
    }
    html+=std::string("<div class=\"inde-object-content\" style=\"")+escape_html(style)+"\">";
    if(kind=="text") {
      const auto start=block.at("start").as_integer(),end=block.at("end").as_integer();
      require(start>=0 && end>=start);
      html+=paragraph(static_cast<std::size_t>(start),static_cast<std::size_t>(end));
    } else if(kind=="image") {
      const auto src=image_data(text(block,"data"),text(block,"sha256"));
      html+="<figure><img src=\""+src+"\" alt=\""+escape_html(block.at("decorative").as_boolean()?"":text(block,"alt"))+"\">";
      if(!text(block,"caption").empty()) html+="<figcaption>"+lines(text(block,"caption"))+"</figcaption>";
      html+="</figure>";plain+=text(block,"caption")+" ";
    } else if(kind=="table") {
      auto rendered=table(block);html+=rendered.first;plain+=rendered.second;
    } else if(kind=="equation") {
      choice(text(block,"mode"),{"block","inline"});
      const auto bytes=ui::publication_math_png(text(block,"source"),text(block,"mode")=="inline");
      auto *encoded=g_base64_encode(bytes.data(),bytes.size());
      const std::string data(encoded);g_free(encoded);
      html+="<figure class=\"inde-equation\"><img src=\"data:image/png;base64,"+data+"\" alt=\""+escape_html(text(block,"source"))+"\">";
      if(!text(block,"label").empty()) html+="<figcaption>"+lines(text(block,"label"))+"</figcaption>";
      html+="</figure>";plain+=text(block,"label")+" ";
    } else if(kind=="result") {html+="<p>"+lines(text(block,"text"))+"</p>";plain+=text(block,"text")+" ";}
    else throw std::runtime_error("Objeto sem tradutor público. Nenhum Site parcial foi gerado.");
    html+="</div></div>";
  }
  return {html+"</div>",plain};
}
std::string object_publication_css() {
  return ".inde-composition{display:grid;grid-template-columns:repeat(1000,minmax(0,1fr));row-gap:1rem;align-items:start}"
         ".inde-object{min-width:0;box-sizing:border-box;display:flex}.inde-object-content{min-width:0;width:100%}"
         ".inde-object figure{margin:0}.inde-object img{max-width:100%;height:auto}.inde-object figcaption{font-size:.9em}"
         ".inde-object p{margin-top:0;white-space:normal}.inde-table-scroll{overflow-x:auto;max-width:100%}"
         ".inde-object table{table-layout:fixed;overflow-wrap:anywhere}.inde-equation img{background:white;border-radius:3px}"
         "@media(max-width:700px){.inde-composition{display:flex;flex-direction:column}.inde-object{order:var(--inde-reading-order);width:100%;padding-inline:0!important}.inde-object-content{max-width:100%}}";
}
}
