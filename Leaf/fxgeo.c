#include "fxgeo.h"
#include <string.h>
static Vertex point(Vec3 o,float yaw,float radius,float angle,float width,float horn,float tilt,
                    float melt,Color color,float u,float v){
    float a=LEAF_PI*.5f-angle*.5f+u*angle;
    float w=width*powf(fmaxf(0,sinf(LEAF_PI*u)),.8f);
    float r=1-w+w*v;
    Vec3 p=V3(r*cosf(a),horn*powf(fabsf(2*u-1),3),r*sinf(a));
    p=V3(p.x*cosf(tilt)-p.y*sinf(tilt),p.x*sinf(tilt)+p.y*cosf(tilt),p.z);
    float edge=smoothstep(0,.5f,v)*(1-smoothstep(.5f,1,v));
    float cut=smoothstep(melt*.82f,fminf(.99f,melt*.82f+.22f),u);
    color.a*=edge*lerpf(.15f,1,powf(u,1.4f))*cut;
    return (Vertex){vadd(o,vmul(rotate_y(p,yaw),radius)),rotate_y(V3(-sinf(tilt),cosf(tilt),0),yaw),color};
}
void leaf_fx_crescent(Mesh *m,Vec3 origin,float yaw,float radius,float angle,
                      float width,float horn,float tilt,float melt,Color color){
    if(!m||radius<=0||color.a<=0)return;
    const int n=48,rings=6;
    melt=clampf(melt,0,.95f);
    for(int i=0;i<n;i++)for(int j=0;j<rings;j++){
        float u=i/(float)n,w=(i+1)/(float)n,v=j/(float)rings,z=(j+1)/(float)rings;
        Vertex a=point(origin,yaw,radius,angle,width,horn,tilt,melt,color,u,v),
            b=point(origin,yaw,radius,angle,width,horn,tilt,melt,color,w,v),
            c=point(origin,yaw,radius,angle,width,horn,tilt,melt,color,w,z),
            d=point(origin,yaw,radius,angle,width,horn,tilt,melt,color,u,z);
        if(i>0)mesh_triangle(m,a,b,d);
        if(i+1<n)mesh_triangle(m,d,b,c);
    }
}
void leaf_fx_ring(Mesh *m,Vec3 o,float radius,float width,float melt,Color color){
    if(!m||radius<=0||width<=0)return;
    const int n=64;Vertex prev[3],next[3];
    for(int i=0;i<=n;i++){
        float a=i*LEAF_TAU/n;
        for(int k=0;k<3;k++){
            float r=fmaxf(.01f,radius-width*.5f+k*width*.5f);
            Color c=color;c.a*=k==1?1-clampf(melt,0,1):0;
            next[k]=(Vertex){vadd(o,V3(cosf(a)*r,0,sinf(a)*r)),V3(0,1,0),c};
        }
        if(i)for(int k=0;k<2;k++){
            mesh_triangle(m,prev[k],next[k+1],next[k]);
            mesh_triangle(m,prev[k],prev[k+1],next[k+1]);
        }
        for(int k=0;k<3;k++)prev[k]=next[k];
    }
}

static Vertex ground_fx(Vec3 p,HeightFn floor,const void *ctx,Color c){
    if(floor)p.y=floor(ctx,p.x,p.z)+.12f;
    return (Vertex){p,V3(0,1,0),c};
}
void leaf_fx_sector(Mesh *m,Vec3 o,float yaw,float half_angle,float inner,float outer,
                    HeightFn floor,const void *ctx,Color color){
    if(!m||outer<=0||inner<0||outer<=inner||half_angle<=0)return;
    const int slices=48,rings=5;
    for(int i=0;i<slices;i++){
        float a=yaw-half_angle+2*half_angle*i/slices,b=yaw-half_angle+2*half_angle*(i+1)/slices;
        for(int j=0;j<rings;j++){
            float r0=lerpf(inner,outer,j/(float)rings),r1=lerpf(inner,outer,(j+1)/(float)rings);
            Color inside=color,outside=color;
            inside.a*=.50f+.50f*j/rings;
            outside.a*=.50f+.50f*(j+1)/rings;
            Vertex v0=ground_fx(vadd(o,V3(sinf(a)*r0,0,cosf(a)*r0)),floor,ctx,inside);
            Vertex v1=ground_fx(vadd(o,V3(sinf(b)*r0,0,cosf(b)*r0)),floor,ctx,inside);
            Vertex v2=ground_fx(vadd(o,V3(sinf(b)*r1,0,cosf(b)*r1)),floor,ctx,outside);
            Vertex v3=ground_fx(vadd(o,V3(sinf(a)*r1,0,cosf(a)*r1)),floor,ctx,outside);
            mesh_triangle(m,v0,v2,v3);if(r0>0)mesh_triangle(m,v0,v1,v2);
        }
    }
}
void leaf_fx_lane(Mesh *m,Vec3 from,Vec3 to,float w,HeightFn floor,const void *ctx,Color color){
    if(!m||w<=0)return;
    Vec3 dir=vsub(to,from);dir.y=0;if(vlen(dir)<.001f)return;
    dir=vunit(dir);Vec3 side=V3(dir.z,0,-dir.x);
    int segments=(int)clampf(ceilf(xzdist(from,to)*2),2,64);
    for(int i=0;i<segments;i++)for(int k=0;k<4;k++){
        Vec3 a=vlerp(from,to,i/(float)segments),b=vlerp(from,to,(i+1)/(float)segments);
        float l=w*(-1+.5f*k),r=l+.5f*w;
        Vertex p=ground_fx(vadd(a,vmul(side,l)),floor,ctx,color),q=ground_fx(vadd(a,vmul(side,r)),floor,ctx,color),
            x=ground_fx(vadd(b,vmul(side,l)),floor,ctx,color),y=ground_fx(vadd(b,vmul(side,r)),floor,ctx,color);
        mesh_triangle(m,p,x,q);mesh_triangle(m,q,x,y);
    }
}

/* The original fx-lane/fx-ring/fx-disc paint soft alpha edges in UV space.
 * Terrain sampling retains the authored lift on a sloped world. */
static uint8_t shell_byte(float f){return (uint8_t)lroundf(clampf(f,0,1)*255);}
static Vertex shell_vertex(Vec3 p,Vec3 n,Color c,float u,float v,LeafShellStyle style){
    Vertex vertex={p,n,c};
    vertex.surface[0]=shell_byte(style.glow*.25f);
    vertex.surface[1]=shell_byte(style.melt);
    vertex.surface[2]=shell_byte(style.seed-floorf(style.seed));
    vertex.surface[3]=shell_byte(style.rim);
    vertex.optics[0]=shell_byte(u);vertex.optics[1]=shell_byte(v);
    return vertex;
}
void leaf_shell_style_range(Mesh *m,size_t first,LeafShellStyle style){
    if(!m||first>=m->count)return;
    Vec3 lo=m->v[first].position,hi=lo;
    for(size_t k=first;k<m->count;k++){
        Vec3 p=m->v[k].position;
        lo=V3(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));
        hi=V3(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));
    }
    for(size_t k=first;k<m->count;k++){
        Vertex v=m->v[k];float u=(v.position.x-lo.x)/fmaxf(.01f,hi.x-lo.x);
        float vv=(v.position.y+v.position.z-lo.y-lo.z)/fmaxf(.01f,hi.y+hi.z-lo.y-lo.z);
        m->v[k]=shell_vertex(v.position,v.normal,v.color,u,vv,style);
    }
}
static float edge_alpha(float x,float low,float high){
    return (low>0?smoothstep(0,low,x):1)*(high>0?smoothstep(0,high,1-x):1);
}
static Vertex shell_floor(Vec3 p,HeightFn floor,const void *ctx,Color c,float u,float v,LeafShellStyle s){
    if(floor)p.y=floor(ctx,p.x,p.z)+.14f;
    return shell_vertex(p,V3(0,1,0),c,u,v,s);
}
void leaf_shell_lane(Mesh *m,Vec3 from,Vec3 to,float w,HeightFn floor,const void *ctx,Color color,LeafShellStyle style,bool low){
    if(!m||w<=0||color.a<=0)return;
    Vec3 dir=vsub(to,from);dir.y=0;if(vlen(dir)<.001f)return;
    dir=vunit(dir);Vec3 side=V3(dir.z,0,-dir.x);
    int across=6,along=(int)clampf(ceilf(xzdist(from,to)*(low?1.25f:2.5f)),8,low?40:64);
    for(int k=0;k<along;k++)for(int j=0;j<across;j++){
        Vertex v[4];const int du[]={0,1,1,0},dv[]={0,0,1,1};
        for(int i=0;i<4;i++){
            float u=(j+du[i])/(float)across,t=(k+dv[i])/(float)along;
            Color c=color;c.a*=edge_alpha(u,.30f,.30f)*edge_alpha(t,0,.30f);
            Vec3 p=vadd(vlerp(from,to,t),vmul(side,w*(2*u-1)));
            v[i]=shell_floor(p,floor,ctx,c,u,t,style);
        }
        mesh_triangle(m,v[0],v[3],v[1]);mesh_triangle(m,v[1],v[3],v[2]);
    }
}
void leaf_shell_sector(Mesh *m,Vec3 o,float yaw,float half,float inner,float outer,
                       HeightFn floor,const void *ctx,Color color,LeafShellStyle style,bool low){
    if(!m||outer<=inner||inner<0||half<=0||color.a<=0)return;
    int slices=(int)clampf(ceilf((2*half/LEAF_TAU)*(low?40:64)),8,64),rings=inner>0?8:6;
    for(int k=0;k<slices;k++)for(int j=0;j<rings;j++){
        Vertex v[4];const int du[]={0,1,1,0},dv[]={0,0,1,1};
        for(int i=0;i<4;i++){
            float u=(k+du[i])/(float)slices,t=(j+dv[i])/(float)rings;
            float a=yaw-half+2*half*u,r=lerpf(inner,outer,t);
            Color c=color;c.a*=inner>0?edge_alpha(t,.4f,.4f):edge_alpha(t,0,.50f);
            v[i]=shell_floor(vadd(o,V3(sinf(a)*r,0,cosf(a)*r)),floor,ctx,c,u,t,style);
        }
        mesh_triangle(m,v[0],v[2],v[3]);if(inner>0||j>0)mesh_triangle(m,v[0],v[1],v[2]);
    }
}

/* Eight faceted faces, no costly tessellation: source orbiting octa charm. */
void leaf_shell_gem(Mesh *m,Vec3 o,Vec3 size,float yaw,Color hue,LeafShellStyle s){
    Vec3 v[6]={V3(size.x,0,0),V3(0,0,size.z),V3(-size.x,0,0),V3(0,0,-size.z),V3(0,size.y,0),V3(0,-size.y,0)};
    for(int k=0;k<6;k++)v[k]=vadd(o,rotate_y(v[k],yaw));
    for(int k=0;k<4;k++)for(int side=0;side<2;side++){
        Vec3 a=v[4+side],b=v[k],c=v[(k+1)%4];if(side==0){Vec3 tmp=b;b=c;c=tmp;}
        Vec3 n=vunit(vcross(vsub(b,a),vsub(c,a)));
        mesh_triangle(m,shell_vertex(a,n,hue,.5f,1,s),shell_vertex(b,n,hue,0,0,s),shell_vertex(c,n,hue,1,0,s));
    }
}
/* Three taper samples make each arm or fork continuous, feathered, and
 * terrain-aware. Only eighteen strips are needed for the six-fold rune. */
static void snow_strip(Mesh *m,Vec3 a,Vec3 b,float width,HeightFn floor,const void *ctx,Color hue,LeafShellStyle s){
    Vec3 side=vunit(vcross(vsub(b,a),V3(0,1,0)));Vertex old[3];
    for(int k=0;k<3;k++){
        float t=k*.5f,r=width*(k==0?.65f:k==1?1:.12f);Vertex next[3];
        for(int j=0;j<3;j++){
            Color c=hue;c.a*=j==1?1:0;
            next[j]=shell_floor(vadd(vlerp(a,b,t),vmul(side,(j-1)*r)),floor,ctx,c,j*.5f,t,s);
        }
        if(k)for(int j=0;j<2;j++){mesh_triangle(m,old[j],next[j],old[j+1]);mesh_triangle(m,old[j+1],next[j],next[j+1]);}
        for(int j=0;j<3;j++)old[j]=next[j];
    }
}
void leaf_shell_snow(Mesh *m,Vec3 o,float radius,HeightFn floor,const void *ctx,Color hue,LeafShellStyle s){
    for(int i=0;i<6;i++){
        float a=i*LEAF_TAU/6;Vec3 d=V3(cosf(a),0,sinf(a));
        snow_strip(m,vadd(o,vmul(d,.13f*radius)),vadd(o,vmul(d,radius)),.04f*radius,floor,ctx,hue,s);
        Vec3 p=vadd(o,vmul(d,.66f*radius));
        for(int sign=-1;sign<=1;sign+=2){
            float b=a+sign*.72f;
            snow_strip(m,p,vadd(p,V3(.28f*radius*cosf(b),0,.28f*radius*sinf(b))),.032f*radius,floor,ctx,hue,s);
        }
    }
}

/* Source thin ring needs only three radial samples. UVs and feathered alpha
 * remain continuous at the seam and the path can follow local terrain. */
void leaf_shell_ring(Mesh *m,Vec3 o,float inner,float outer,HeightFn floor,const void *ctx,Color hue,LeafShellStyle s,bool low){
    if(!m||outer<=inner||inner<0||hue.a<=0||s.glow<=0)return;
    int n=low?40:64;Vertex old[3];
    for(int i=0;i<=n;i++){
        float u=i/(float)n,a=u*LEAF_TAU;Vertex now[3];
        for(int k=0;k<3;k++){
            float t=k*.5f,r=lerpf(inner,outer,t);Color c=hue;c.a*=k==1?1:0;
            now[k]=shell_floor(vadd(o,V3(sinf(a)*r,0,cosf(a)*r)),floor,ctx,c,u,t,s);
        }
        if(i)for(int k=0;k<2;k++){mesh_triangle(m,old[k],now[k+1],now[k]);mesh_triangle(m,old[k],old[k+1],now[k+1]);}
        for(int k=0;k<3;k++)old[k]=now[k];
    }
}

/* Original weather-funnel mesh: two instances rotate independently.
   Source 48 x 22 subdivisions; a 24 x 11 LOD preserves the silhouette. */
static Vertex funnel_point(Vec3 origin,float radius,float height,float yaw,Color tint,
                           LeafVortexStyle style,float u,float h){
    float a=LEAF_TAU*u;
    float r=(.10f+.80f*powf(h,1.5f))*(1+.065f*sinf(5*a+8*h));
    Vec3 p=V3(r*cosf(a)+.19f*h*h*sinf(4*h),h,r*sinf(a)+.16f*h*h*cosf(5*h));
    Vec3 n=V3(cosf(a)/radius,-1.2f*sqrtf(h)/height,sinf(a)/radius);
    Vertex v={.position=vadd(origin,rotate_y(V3(p.x*radius,p.y*height,p.z*radius),yaw)),
        .normal=vunit(rotate_y(n,yaw)),.color=tint};
    v.surface[0]=(uint8_t)lroundf(clampf(style.strength,0,1)*255);
    v.surface[1]=(uint8_t)lroundf(clampf(style.age/8,0,1)*255);
    v.surface[2]=(uint8_t)lroundf(clampf(style.seed/8,0,1)*255);
    v.surface[3]=(uint8_t)lroundf(clampf(style.family/3.f,0,1)*255);
    v.optics[0]=(uint8_t)lroundf(u*255);
    v.optics[1]=(uint8_t)lroundf(h*255);
    return v;
}
void leaf_vortex_funnel(Mesh *m,Vec3 origin,float radius,float height,float yaw,
                        Color tint,LeafVortexStyle style,bool low){
    if(!m||radius<=0||height<=0||style.strength<=0||tint.a<=0)return;
    int n=low?24:48,rows=low?11:22;
    Vertex previous[49],next[49];
    for(int i=0;i<=n;i++)previous[i]=funnel_point(origin,radius,height,yaw,tint,style,(float)i/n,0);
    for(int j=1;j<=rows;j++){
        for(int i=0;i<=n;i++)next[i]=funnel_point(origin,radius,height,yaw,tint,style,(float)i/n,(float)j/rows);
        for(int i=0;i<n;i++){
            mesh_triangle(m,previous[i],next[i],previous[i+1]);
            mesh_triangle(m,previous[i+1],next[i],next[i+1]);
        }
        memcpy(previous,next,(size_t)(n+1)*sizeof *next);
    }
}

void leaf_glow_style_range(Mesh *m,size_t first,float intensity){
    if(!m)return;
    uint8_t value=(uint8_t)lroundf(clampf(intensity/4,0,1)*255);
    for(size_t i=first;i<m->count;i++)m->v[i].surface[0]=value;
}
static Vec3 glow_point(Vec3 o,float r,float a,HeightFn floor,const void *ctx){
    Vec3 p=vadd(o,V3(r*sinf(a),0,r*cosf(a)));
    if(floor)p.y=o.y+floor(ctx,p.x,p.z);
    return p;
}
void leaf_glow_annulus(Mesh *m,Vec3 o,float inner,float outer,HeightFn floor,
                        const void *ctx,Color hue,float intensity,bool low){
    if(!m||inner<0||outer<=inner||intensity<=0)return;
    size_t first=m->count;int n=low?48:64;
    for(int j=0;j<n;j++){
        float a=j*LEAF_TAU/n,b=(j+1)*LEAF_TAU/n;
        Vec3 p=glow_point(o,inner,a,floor,ctx),q=glow_point(o,inner,b,floor,ctx);
        Vec3 v=glow_point(o,outer,a,floor,ctx),w=glow_point(o,outer,b,floor,ctx);
        mesh_flat(m,p,v,w,hue);if(inner>0)mesh_flat(m,p,w,q,hue);
    }
    leaf_glow_style_range(m,first,intensity);
}
void leaf_glow_rune_ring(Mesh *m,Vec3 o,float r,float yaw,HeightFn floor,
                         const void *ctx,Color hue,float intensity,bool low){
    if(r<=0||intensity<=0)return;
    leaf_glow_annulus(m,o,r*.97f,r*1.03f,floor,ctx,hue,intensity,low);
    leaf_glow_annulus(m,o,r*.718f,r*.762f,floor,ctx,hue,intensity,low);
    size_t first=m->count;
    for(int i=0;i<24;i++){
        float a=yaw+i*LEAF_TAU/24;
        mesh_box(m,glow_point(o,r*.87f,a,floor,ctx),V3(.0175f*r,.01f,.08f*r),a,hue);
    }
    for(int i=0;i<6;i++){
        float a=yaw+i*LEAF_TAU/6;
        mesh_box(m,glow_point(o,r*.50f,a,floor,ctx),V3(.055f*r,.01f,.055f*r),a+LEAF_PI/4,hue);
    }
    leaf_glow_style_range(m,first,intensity);
}
