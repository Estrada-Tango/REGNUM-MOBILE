#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace GpsRouteMath {
struct Point { float x, y; };
inline bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y); }
// Quadratic corner fillets, limited to 8 m and 20% of each adjacent edge.
// This affects only the displayed road polyline, never server destination or pathfinding.
inline std::vector<Point> rounded(const std::vector<Point>& points) {
    if(points.size()<3)return points;
    std::vector<Point> out;out.reserve(points.size()*5);out.push_back(points.front());
    for(size_t i=1;i+1<points.size();++i){
        const Point a=points[i-1],b=points[i],c=points[i+1];
        const float u=std::hypot(a.x-b.x,a.y-b.y),v=std::hypot(c.x-b.x,c.y-b.y);
        if(u<.05f||v<.05f){out.push_back(b);continue;}
        const float cut=std::min({8.f,u*.2f,v*.2f});
        Point p{b.x+(a.x-b.x)*cut/u,b.y+(a.y-b.y)*cut/u};
        Point q{b.x+(c.x-b.x)*cut/v,b.y+(c.y-b.y)*cut/v};
        out.push_back(p);
        for(int j=1;j<=4;++j){const float t=j*.25f,k=1.f-t;out.push_back({k*k*p.x+2*k*t*b.x+t*t*q.x,k*k*p.y+2*k*t*b.y+t*t*q.y});}
    }
    out.push_back(points.back());return out;
}
// Intersect segment with the circular radar in normalized radar coordinates.
// Do not clamp individual nodes to the rim (that would draw false arcs).
inline bool clip(Point& a, Point& b, float radius) {
    if (!finite(a) || !finite(b) || !std::isfinite(radius) || radius <= 0) return false;
    const double x=a.x, y=a.y, dx=double(b.x)-x, dy=double(b.y)-y;
    const double A=dx*dx+dy*dy, B=2*(x*dx+y*dy), C=x*x+y*y-double(radius)*radius;
    if (A < 1e-12) return false;
    const double disc=B*B-4*A*C;
    if (disc <= 0) return false;
    const double r=std::sqrt(disc), lo=std::max(0.0,(-B-r)/(2*A)), hi=std::min(1.0,(-B+r)/(2*A));
    if (hi-lo < 1e-7) return false;
    a={float(x+lo*dx),float(y+lo*dy)}; b={float(x+hi*dx),float(y+hi*dy)};
    return finite(a)&&finite(b);
}
}
