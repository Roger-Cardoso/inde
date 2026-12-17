#include "river_profile.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace inde::carto {
std::size_t RiverProfile::bytes() const {
  return sizeof(RiverProfile) + points.capacity()*sizeof(Point) + flows.capacity()*sizeof(double);
}
RiverProfile river_profile(const std::vector<Point> &points,
                           const std::vector<double> &flows, double tolerance,
                           std::stop_token stop) {
  if(points.size()!=flows.size() || !std::isfinite(tolerance) || tolerance<0)
    throw std::runtime_error("Perfil de vazão inválido.");
  RiverProfile result;
  for(std::size_t i=0;i<points.size();++i) {
    if(stop.stop_requested())throw std::runtime_error("Perfil de rio cancelado.");
    const auto p=points[i];const double flow=flows[i];
    if(!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(flow) || flow<0)
      throw std::runtime_error("Amostra de rio inválida.");
    if(!i || i+1==points.size() ||
       std::hypot(p.x-result.points.back().x,p.y-result.points.back().y)>=tolerance ||
       std::abs(std::log1p(flow)-std::log1p(result.flows.back()))>=.35) {
      result.points.push_back(p);result.flows.push_back(flow);
    }
  }
  // Attribute-aware corner cutting: same endpoints and flow interpolation on
  // every tile. No random displacement or change to the drainage network.
  for(int pass=0;pass<2 && result.points.size()>2;++pass) {
    RiverProfile next;next.points.reserve(result.points.size()*2);next.flows.reserve(result.flows.size()*2);
    next.points.push_back(result.points.front());next.flows.push_back(result.flows.front());
    for(std::size_t i=1;i<result.points.size();++i) {
      if((i&255U)==0 && stop.stop_requested())throw std::runtime_error("Perfil de rio cancelado.");
      const auto a=result.points[i-1],b=result.points[i];const double qa=result.flows[i-1],qb=result.flows[i];
      for(const double t:{.25,.75}) {
        next.points.push_back({a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t});next.flows.push_back(qa+(qb-qa)*t);
      }
    }
    next.points.push_back(result.points.back());next.flows.push_back(result.flows.back());result=std::move(next);
  }
  return result;
}
double river_width(double flow,int order,double pixels_per_cell,double dry_ratio) {
  const double scale=std::clamp(std::sqrt(std::max(0.,pixels_per_cell)*.2),.8,2.2);
  return std::clamp(.22+std::max(0,order)*.07+std::log1p(std::max(0.,flow))*.14,.38,3.4)*scale*
         std::sqrt(std::clamp(dry_ratio,.05,1.));
}
void river_ribbon(const Cairo::RefPtr<Cairo::Context> &cr,
                  const std::vector<Point> &path,const std::vector<double> &flows,
                  int order,double pixels,int grid_width,double dry_ratio) {
  if(path.size()<2)return;
  if(path.size()!=flows.size() || !std::isfinite(pixels) || pixels<=0 || grid_width<=0)
    throw std::runtime_error("Faixa de rio inválida.");
  cr->begin_new_path();cr->set_fill_rule(Cairo::Context::FillRule::WINDING);
  const auto radius=[&](std::size_t i){return river_width(flows[i],order,pixels/grid_width,dry_ratio)*.5/pixels;};
  std::vector<Point> left,right;left.reserve(path.size());right.reserve(path.size());
  auto normal=[](Point a,Point b) {const double length=std::hypot(b.x-a.x,b.y-a.y);return length>1e-15?Point{-(b.y-a.y)/length,(b.x-a.x)/length}:Point{};};
  for(std::size_t i=0;i<path.size();++i) {
    const auto before=normal(path[i ? i-1 : i],path[i]),after=normal(path[i],path[std::min(i+1,path.size()-1)]);
    Point n{before.x+after.x,before.y+after.y};const double length=std::hypot(n.x,n.y);
    if(length>1e-12){n.x/=length;n.y/=length;}else n=std::hypot(after.x,after.y)>0?after:before;
    const double r=radius(i);left.push_back({path[i].x+n.x*r,path[i].y+n.y*r});right.push_back({path[i].x-n.x*r,path[i].y-n.y*r});
  }
  // A single bounded ribbon, without an arc at every sample. Averaged normals
  // avoid miter spikes and keep the display inside the radius envelope.
  cr->move_to(right.front().x,right.front().y);
  for(std::size_t i=1;i<right.size();++i)cr->line_to(right[i].x,right[i].y);
  for(auto it=left.rbegin();it!=left.rend();++it)cr->line_to(it->x,it->y);
  cr->close_path();
  // Same winding as the ribbon; one fill avoids alpha accumulation.
  for(const auto i:{std::size_t{0},path.size()-1}) {
    cr->begin_new_sub_path();cr->arc(path[i].x,path[i].y,radius(i),0,2*std::numbers::pi);cr->close_path();
  }
  cr->fill();
}
} // namespace inde::carto
