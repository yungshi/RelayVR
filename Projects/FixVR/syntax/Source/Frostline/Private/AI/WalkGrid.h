#pragma once
#include "RelayMatch.h"
#include <vector>
#include <unordered_map>
namespace Frost {
struct WalkPolygon {
    V center;
    std::vector<V> corners;
    std::vector<int> links;
    // gx, gy, width, height, followed by measured elevations on a 24 cm lattice.
    std::vector<float> support;
};
class WalkGrid {
public:
    std::vector<WalkPolygon> polys;
    bool Index(){
        buckets.clear();
        if(polys.empty()||polys.size()>10000)return false;
        for(int i=0;i<int(polys.size());i++){
            const auto& node=polys[i];
            if(node.corners.size()<3||!Finite(node.center))return false;
            const auto& h=node.support;
            if(!h.empty()){
                if(h.size()<8||h.size()>16388)return false;
                for(int j=0;j<4;++j)if(!std::isfinite(h[j])||std::abs(h[j])>50000||std::floor(h[j])!=h[j])return false;
                if(h[2]<2||h[3]<2||h[2]>128||h[3]>128||int(h.size())!=4+int(h[2])*int(h[3]))return false;
                for(size_t j=4;j<h.size();++j)if(h[j]!=-100000.f&&!(std::abs(h[j])<5000.f))return false;
            }
            for(int n:node.links)if(n<0||n>=int(polys.size())||n==i)return false;
            V low=node.center,high=low;
            for(V v:node.corners){
                if(!Finite(v))return false;
                low.x=std::min(low.x,v.x);low.y=std::min(low.y,v.y);
                high.x=std::max(high.x,v.x);high.y=std::max(high.y,v.y);
            }
            if(high.x-low.x>8192||high.y-low.y>8192)return false;
            for(int x=Cell(low.x-80);x<=Cell(high.x+80);++x)
                for(int y=Cell(low.y-80);y<=Cell(high.y+80);++y)
                    buckets[Key(x,y)].push_back(i);
        }
        return true;
    }
    int Region(V p)const{
        if(!Finite(p))return -1;
        const auto found=buckets.find(Key(Cell(p.x),Cell(p.y)));
        if(found==buckets.end())return -1;
        float best=81*81;int result=-1;
        for(int n:found->second){
            const V d=Nearest(n,p)-p;
            float s=d.len2()+d.z*d.z;
            if(s<best){best=s;result=n;}
        }
        return result;
    }
    V Slide(V origin,V delta)const{
        return SlideChecked(origin,delta,[](V,V&){return true;});
    }
    template<class ValidateStep>
    V SlideChecked(V origin,V delta,ValidateStep accept)const{
        if(!Finite(delta)||delta.len2()<1.e-7f)return origin;
        int cell=Region(origin);
        if(cell<0)return origin;
        const int steps=std::clamp(int(delta.len()*.075f)+1,1,512);
        V part=delta*(1.f/float(steps));part.z=0;
        for(int k=0;k<steps;k++){
            auto advance=[&](V d){
                int nextCell=cell;
                V next=Step(nextCell,origin,d);
                if((next-origin).len2()<1.e-7f||!accept(origin,next))return false;
                cell=nextCell;origin=next;return true;
            };
            if(advance(part))continue;
            // Preserve a tangential direction if the full-size body meets a corner.
            if(std::abs(part.x)<.001f||std::abs(part.y)<.001f)break;
            V first{part.x,0},second{0,part.y};
            if(std::abs(part.y)>std::abs(part.x))std::swap(first,second);
            if(!advance(first)&&!advance(second))break;
        }
        return origin;
    }
    bool Clear(V a,V b)const{
        int cell=Region(a);
        if(cell<0||!Finite(b))return false;
        V p=a;
        V delta=b-a;
        const int steps=std::clamp(int(delta.len()*.0625f)+1,1,1024);
        V part=delta*(1.f/float(steps));part.z=0;
        for(int k=0;k<steps;k++){
            p=Step(cell,p,part);
            if((p-(a+part*float(k+1))).len2()>2.25f)return false;
        }
        return std::abs(p.z-b.z)<34.f;
    }
    // Project onto the convex Recast polygon. Interpolate elevation in the
    // triangle fan so a ramp and the floor underneath it stay distinct.
    V Nearest(int n,V p)const{
        const auto& poly=polys[n];const V center=poly.center;
        V out=center;float best=1.e30f;
        V a=poly.corners.back();
        for(V b:poly.corners){
            V edge=b-a,u=a-center,v=b-center,r=p-center;
            const float det=Cross(u,v);
            if(std::abs(det)>1.e-5f){
                float su=Cross(r,v)/det,sv=Cross(u,r)/det;
                if(su>=-1.e-5f&&sv>=-1.e-5f&&su+sv<=1.00001f)
                    return Fit(poly,{p.x,p.y,center.z+su*u.z+sv*v.z});
            }
            V q=a+edge*std::clamp((p-a).dot(edge)/std::max(.00001f,edge.len2()),0.f,1.f);
            float d=(q-p).len2();
            if(d<best){out=q;best=d;}
            a=b;
        }
        return Fit(poly,out);
    }
private:
    static V Fit(const WalkPolygon& poly,V p){
        const auto& h=poly.support;
        if(h.empty())return p;
        float u=p.x/24.f-h[0],v=p.y/24.f-h[1];
        const int w=int(h[2]),height=int(h[3]);
        if(u<-.01f||v<-.01f||u>w-.99f||v>height-.99f)return p;
        int x=std::clamp(int(u),0,w-2),y=std::clamp(int(v),0,height-2);
        u=std::clamp(u-x,0.f,1.f);v=std::clamp(v-y,0.f,1.f);
        const int base=4+x+y*w;
        float sum=0.f,z=0.f;
        auto add=[&](int i,float weight){
            if(h[i]!=-100000.f){sum+=weight;z+=weight*h[i];}
        };
        add(base,(1-u)*(1-v));add(base+1,u*(1-v));
        add(base+w,(1-u)*v);add(base+w+1,u*v);
        if(sum>.001f)p.z=z/sum;
        return p;
    }
    std::unordered_map<int,std::vector<int>> buckets;
    static bool Finite(V p){return std::abs(p.x)<1000000&&std::abs(p.y)<1000000&&std::abs(p.z)<1000000;}
    static float Cross(V a,V b){return a.x*b.y-a.y*b.x;}
    static int Cell(float x){return int(std::floor(x/240.f));}
    static int Key(int x,int y){return x*10000+y;}
    V Step(int& cell,V p,V d)const{
        V target=p+d;
        int chosen=cell;
        V out=Nearest(cell,target);
        float best=(out-target).len2();
        if(best>.0001f){
            for(int next:polys[cell].links){
                V q=Nearest(next,target);
                float score=(q-target).len2();
                if(score+.0001f<best&&std::abs(q.z-p.z)<42.f){
                    chosen=next;out=q;best=score;
                }
            }
        }
        if(std::abs(out.z-p.z)>=42.f)return p;
        cell=chosen;
        return out;
    }
};
}
