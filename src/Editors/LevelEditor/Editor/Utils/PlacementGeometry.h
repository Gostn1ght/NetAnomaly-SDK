#pragma once
// Pure, read-only geometry queries. All coordinates are world metres.
// SAT-style strict straddling excludes coplanar faces and resting contact.
// Triangle BVHs avoid treating empty spaces (e.g. under a desk) as solids.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace PlacementGeometry
{
    constexpr float tolerance = 0.00015f;
    struct V
    {
        float x = 0, y = 0, z = 0;
        float axis(int i) const { return i == 0 ? x : (i == 1 ? y : z); }
        V operator+(V v) const { return {x+v.x,y+v.y,z+v.z}; }
        V operator-(V v) const { return {x-v.x,y-v.y,z-v.z}; }
        V operator*(float t) const { return {x*t,y*t,z*t}; }
    };
    inline float dot(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
    inline V cross(V a, V b) { return { a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x }; }
    inline float length(V a) { return std::sqrt(dot(a,a)); }
    inline float low(float a, float b) { return a < b ? a : b; }
    inline float high(float a, float b) { return a > b ? a : b; }
    inline V lower(V a, V b) { return {low(a.x,b.x),low(a.y,b.y),low(a.z,b.z)}; }
    inline V higher(V a, V b) { return {high(a.x,b.x),high(a.y,b.y),high(a.z,b.z)}; }
    inline bool finitePoint(V a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
    struct Bounds
    {
        V lo{1e30f,1e30f,1e30f}, hi{-1e30f,-1e30f,-1e30f};
        void add(V p) { lo=lower(lo,p); hi=higher(hi,p); }
        Bounds moved(V d) const { return {lo+d,hi+d}; }
        bool overlaps(Bounds b, float t=tolerance) const
        {
            return hi.x-b.lo.x>t && b.hi.x-lo.x>t &&
                   hi.y-b.lo.y>t && b.hi.y-lo.y>t &&
                   hi.z-b.lo.z>t && b.hi.z-lo.z>t;
        }
        bool contains(V p) const { return overlaps({p,p}); }
        bool onLine(V p, V reciprocal) const
        {
            float a=-1e30f, b=1e30f;
            for (int i=0;i<3;++i)
            {
                const float l=(lo.axis(i)-p.axis(i))*reciprocal.axis(i);
                const float h=(hi.axis(i)-p.axis(i))*reciprocal.axis(i);
                a=high(a,low(l,h)); b=low(b,high(l,h));
            }
            return a<=b+tolerance;
        }
    };
    struct Triangle
    {
        V p[3], n;
        Bounds box;
        V centre() const { return (p[0]+p[1]+p[2])*(1.f/3.f); }
    };

    // Intersect a triangle with the other triangle's plane. Return the range
    // of the resulting segment along the common line, in a nearby local frame.
    inline bool slice(const Triangle& t, V delta, V otherPoint, V normal, V axis, V origin, float& a, float& b)
    {
        float s[3];
        for (int i=0;i<3;++i) s[i]=dot((t.p[i]+delta)-otherPoint,normal);
        if (low(s[0],low(s[1],s[2]))>=-tolerance || high(s[0],high(s[1],s[2]))<=tolerance) return false;
        a=1e30f; b=-1e30f;
        for (int i=0;i<3;++i)
        {
            const int j=(i+1)%3;
            if ((s[i]<0)==(s[j]<0)) continue;
            const V q=t.p[i]+delta-origin + (t.p[j]-t.p[i])*(s[i]/(s[i]-s[j]));
            const float d=dot(q,axis);
            a=low(a,d); b=high(b,d);
        }
        return true;
    }
    inline bool crosses(const Triangle& a, V delta, const Triangle& b)
    {
        V line=cross(a.n,b.n);
        const float span=length(line);
        if (span<1e-6f) return false;
        line=line*(1.f/span);
        float a0,a1,b0,b1;
        return slice(a,delta,b.p[0],b.n,line,b.p[0],a0,a1) &&
               slice(b,{},a.p[0]+delta,a.n,line,b.p[0],b0,b1) &&
               low(a1,b1)-high(a0,b0)>tolerance;
    }

    struct Node { Bounds box; int first=0, end=0, left=-1, right=-1; };
    struct Shape
    {
        std::vector<Triangle> triangles;
        std::vector<Node> nodes;
        void add(V a,V b,V c)
        {
            V n=cross(b-a,c-a);
            const float s=length(n);
            if (s<1.e-10f) return;
            Triangle t{{a,b,c},n*(1.f/s),{}};
            t.box.add(a); t.box.add(b); t.box.add(c);
            triangles.push_back(t);
        }
        int build(int begin,int end)
        {
            Node n;
            n.first=begin; n.end=end;
            for (int i=begin;i<end;++i)
            {
                n.box.add(triangles[i].box.lo); n.box.add(triangles[i].box.hi);
            }
            const int id=static_cast<int>(nodes.size());
            nodes.push_back(n);
            if (end-begin>8)
            {
                const V size=n.box.hi-n.box.lo;
                int axis=size.x>size.y ? 0 : 1;
                if (size.z>size.axis(axis)) axis=2;
                const int mid=begin+(end-begin)/2;
                std::nth_element(triangles.begin()+begin,triangles.begin()+mid,triangles.begin()+end,
                    [axis](const Triangle& a,const Triangle& b){ return a.centre().axis(axis)<b.centre().axis(axis); });
                const int left=build(begin,mid), right=build(mid,end);
                nodes[id].left=left; nodes[id].right=right;
            }
            return id;
        }
        bool finish()
        {
            if (triangles.empty()) return false;
            nodes.clear(); nodes.reserve(1+triangles.size()/2);
            build(0,static_cast<int>(triangles.size()));
            return true;
        }

        // Test both halves of a non-axis-aligned ray. This rejects an open
        // tabletop/floor on one side of the sample. Edge hits retry a new ray.
        struct Parity { unsigned front=0, back=0; bool edge=false, boundary=false; };
        void trace(int id,V p,V dir,V inv,Parity& hits) const
        {
            const Node& n=nodes[id];
            if (hits.edge || hits.boundary || !n.box.onLine(p,inv)) return;
            if (n.left>=0) { trace(n.left,p,dir,inv,hits); trace(n.right,p,dir,inv,hits); return; }
            for (int i=n.first;i<n.end;++i)
            {
                const auto& t=triangles[i];
                const V a=t.p[1]-t.p[0], b=t.p[2]-t.p[0];
                const V h=cross(dir,b), s=p-t.p[0];
                const float determinant=dot(a,h);
                if (std::abs(determinant)<1e-10f) continue;
                const float u=dot(s,h)/determinant;
                if (u< -1e-6f || u>1.000001f) continue;
                const V q=cross(s,a);
                const float v=dot(dir,q)/determinant;
                if (v< -1e-6f || u+v>1.000001f) continue;
                const float distance=dot(b,q)/determinant;
                if (std::abs(distance)<=tolerance) { hits.boundary=true; return; }
                if (u<1e-6f || v<1e-6f || u+v>0.999999f) { hits.edge=true; return; }
                if (distance<0) ++hits.back; else ++hits.front;
            }
        }
        bool inside(V p) const
        {
            if (!nodes[0].box.contains(p)) return false;
            int votes=0;
            for (V direction : {V{.811f,.291f,.507f}, V{-.237f,.929f,.282f}, V{.345f,-.613f,.709f}})
            {
                Parity hits;
                trace(0,p,direction,{1.f/direction.x,1.f/direction.y,1.f/direction.z},hits);
                if (hits.boundary) return false;
                if (hits.edge) continue;
                if (!(hits.front & hits.back & 1u)) return false;
                if (++votes==2) return true;
            }
            return false;
        }
        bool cuts(int a,V delta,const Shape& other,int b) const
        {
            const Node& left=nodes[a]; const Node& right=other.nodes[b];
            if (!left.box.moved(delta).overlaps(right.box)) return false;
            if (left.left>=0 && (right.left<0 || left.end-left.first>right.end-right.first))
                return cuts(left.left,delta,other,b) || cuts(left.right,delta,other,b);
            if (right.left>=0)
                return cuts(a,delta,other,right.left) || cuts(a,delta,other,right.right);
            for (int i=left.first;i<left.end;++i)
                for (int j=right.first;j<right.end;++j)
                    if (triangles[i].box.moved(delta).overlaps(other.triangles[j].box) &&
                        crosses(triangles[i],delta,other.triangles[j])) return true;
            return false;
        }
        bool hasInsideSample(V delta,const Shape& other) const
        {
            // Bounded secondary containment pass for nested or aligned shells.
            int tested=0;
            for (const auto& t : triangles)
            {
                if (!t.box.moved(delta).overlaps(other.nodes[0].box)) continue;
                for (V p : {t.centre(),t.p[0],t.p[1],t.p[2]})
                {
                    if (!other.nodes[0].box.contains(p+delta)) continue;
                    if (other.inside(p+delta)) return true;
                    if (++tested>=24) return false;
                }
            }
            return false;
        }
        bool overlaps(V delta,const Shape& other) const
        {
            const Bounds a=nodes[0].box.moved(delta), b=other.nodes[0].box;
            if (!a.overlaps(b)) return false;
            if (cuts(0,delta,other,0)) return true;
            const V centre=(higher(a.lo,b.lo)+lower(a.hi,b.hi))*.5f;
            return (inside(centre-delta) && other.inside(centre)) ||
                hasInsideSample(delta,other) || other.hasInsideSample(delta*(-1.f),*this);
        }
    };

    // Search near the original pose first. A full query must clear every
    // neighbour. No intermediate position is ever applied to the live scene.
    template<class Test>
    bool nearest(bool fixedHeight,float limit,Test&& blocked,V& result)
    {
        constexpr float diagonal=.70710678118f;
        const V axes[]={{1,0,0},{-1,0,0},{0,0,1},{0,0,-1},
            {diagonal,0,diagonal},{diagonal,0,-diagonal},{-diagonal,0,diagonal},{-diagonal,0,-diagonal},
            {0,1,0},{0,-1,0}};
        float best=limit+.001f;
        bool found=false;
        for (int k=0;k<(fixedHeight?8:10);++k)
        {
            const V dir=axes[k];
            const float reach=low(best,limit);
            float prev=0;
            for (float d=low(.002f,reach);;d=low(d*1.50f,reach))
            {
                if (!blocked(dir*d))
                {
                    float l=prev,h=d;
                    for (int j=0;j<16 && h-l>0.00015f;++j)
                    {
                        const float m=(l+h)*.5f;
                        if (blocked(dir*m)) l=m; else h=m;
                    }
                    const float gap=low(h+.001f,reach);
                    if (gap>h && !blocked(dir*gap)) h=gap;
                    if (h<best) { result=dir*h; best=h; found=true; }
                    break;
                }
                if (d>=reach) break;
                prev=d;
            }
        }
        return found;
    }
}

