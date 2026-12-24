#include "model.h"
#include <stdlib.h>
#include <string.h>
#define MESH_MAX_VERTICES 3000000u
void mesh_retain_color(Mesh *m,size_t first,float fraction) {
    uint8_t value=(uint8_t)lroundf(255*clampf(fraction,0,1));
    for(size_t i=first;i<m->count;i++)m->v[i].art[0]=value;
}
void mesh_vertex_weight(Mesh *m,size_t first,float weight){
    uint8_t value=(uint8_t)lroundf(clampf(weight,0,1)*255);
    for(size_t i=first;i<m->count;i++)m->v[i].art[1]=value;
}
void mesh_plant_pigment(Mesh *m,size_t first,float bark,float foliage) {
    uint8_t b=(uint8_t)lroundf(255*clampf(bark,0,1)),f=(uint8_t)lroundf(255*clampf(foliage,0,1));
    for(size_t i=first;i<m->count;i++) {
        m->v[i].art[2]=b;
        m->v[i].art[3]=f;
    }
}
void mesh_architecture_pigment(Mesh *m,size_t first,LeafPaintPattern pattern){
    if(!m||pattern<LEAF_PAINT_PLASTER||pattern>LEAF_PAINT_COBBLE)return;
    for(size_t i=first;i<m->count;i++){m->v[i].art[2]=(uint8_t)(pattern<=LEAF_PAINT_EARTH?24*pattern:pattern);m->v[i].art[3]=0;}
}
void mesh_storybook_pigment(Mesh *m,size_t first,float retention) {
    mesh_retain_color(m,first,retention);
    for(size_t i=first;i<m->count;i++){m->v[i].art[2]=188;m->v[i].art[3]=0;}
}
void mesh_storybook_coat(Mesh *m,size_t first,float retention) {
    mesh_storybook_pigment(m,first,retention);
    for(size_t i=first;i<m->count;i++)m->v[i].art[2]=184;
}
void mesh_clear(Mesh *m) {
    m->count = 0;
    m->failed = false;
}
void mesh_free(Mesh *m) {
    free(m->v);
    *m = (Mesh){0};
}
Vertex *mesh_extend(Mesh *m,size_t count){
    if(!m||m->failed||count%3||count>MESH_MAX_VERTICES-m->count)return NULL;
    if(m->count+count>m->capacity){
        size_t n=m->capacity?m->capacity:4096;
        while(n<m->count+count)n=n>MESH_MAX_VERTICES/2?MESH_MAX_VERTICES:n*2;
        Vertex *v=realloc(m->v,n*sizeof *v);if(!v)return NULL;
        m->v=v;m->capacity=n;
    }
    Vertex *out=m->v+m->count;m->count+=count;return out;
}
bool mesh_append_vertices(Mesh *m,const Vertex *vertices,size_t count){
    if(!count)return m&&!m->failed;
    if(!vertices)return false;
    Vertex *out=mesh_extend(m,count);if(!out)return false;
    memcpy(out,vertices,count*sizeof *vertices);return true;
}
void mesh_triangle(Mesh *m, Vertex a, Vertex b, Vertex c) {
    if (m->failed)
        return;
    if (m->count + 3 > m->capacity) {
        size_t n = m->capacity ? m->capacity * 2 : 4096;
        if (n > MESH_MAX_VERTICES)
            n = MESH_MAX_VERTICES;
        if (n < m->count + 3) {
            m->failed = true;
            return;
        }
        Vertex *v = realloc(m->v, n * sizeof *v);
        if (!v) {
            m->failed = true;
            return;
        }
        m->v = v;
        m->capacity = n;
    }
    m->v[m->count++] = a;
    m->v[m->count++] = b;
    m->v[m->count++] = c;
}
void mesh_flat(Mesh *m, Vec3 a, Vec3 b, Vec3 c, Color color) {
    Vec3 n = vunit(vcross(vsub(b, a), vsub(c, a)));
    mesh_triangle(m, (Vertex){a, n, color}, (Vertex){b, n, color}, (Vertex){c, n, color});
}
static void quad(Mesh *m, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color) {
    mesh_flat(m, a, b, c, color);
    mesh_flat(m, a, c, d, color);
}
void mesh_box(Mesh *m, Vec3 p, Vec3 h, float yaw, Color color) {
    Vec3 v[8];
    for (int i = 0; i < 8; i++)
        v[i] =
            vadd(p, rotate_y(V3(i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z), yaw));
    static const int faces[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4},
                                    {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
    for (int i = 0; i < 6; i++)
        quad(m, v[faces[i][0]], v[faces[i][1]], v[faces[i][2]], v[faces[i][3]], color);
}
/* Six central faces, twelve edge quads and eight corner triangles.
   The interpolated normals soften bevels without dense subdivisions. */
static Vertex chamfer_vertex(Vec3 center,const float half[3],float bevel,
                             int axis,const int sign[3],float yaw,Color color) {
    float a[3]={0,0,0},n[3]={0,0,0};
    for(int i=0;i<3;i++) a[i]=sign[i]*(half[i]-(i==axis?0:bevel));
    n[axis]=(float)sign[axis];
    return (Vertex){vadd(center,rotate_y(V3(a[0],a[1],a[2]),yaw)),
                    rotate_y(V3(n[0],n[1],n[2]),yaw),color};
}
static void chamfer_triangle(Mesh *m,Vertex a,Vertex b,Vertex c) {
    Vec3 outward=vadd(a.normal,vadd(b.normal,c.normal));
    if(vdot(vcross(vsub(b.position,a.position),vsub(c.position,a.position)),outward)<0)
        mesh_triangle(m,a,c,b);
    else mesh_triangle(m,a,b,c);
}
static void chamfer_quad(Mesh *m,Vertex a,Vertex b,Vertex c,Vertex d) {
    chamfer_triangle(m,a,b,c);chamfer_triangle(m,a,c,d);
}
void mesh_beveled_box(Mesh *m,Vec3 p,Vec3 h,float bevel,float yaw,Color color) {
    float half[3]={h.x,h.y,h.z};
    bevel=fminf(bevel,.45f*fminf(h.x,fminf(h.y,h.z)));
    if(bevel<=.0001f){mesh_box(m,p,h,yaw,color);return;}
    for(int axis=0;axis<3;axis++) {
        int b=(axis+1)%3,c=(axis+2)%3;
        for(int side=-1;side<=1;side+=2) {
            int sign[3]={1,1,1};sign[axis]=side;
            Vertex corners[4];
            for(int j=0;j<4;j++) {
                sign[b]=(j==0||j==3)?-1:1;
                sign[c]=j<2?-1:1;
                corners[j]=chamfer_vertex(p,half,bevel,axis,sign,yaw,color);
            }
            chamfer_quad(m,corners[0],corners[1],corners[2],corners[3]);
        }
    }
    for(int a=0;a<3;a++) for(int b=a+1;b<3;b++) {
        int c=3-a-b;
        for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2) {
            int sign[3]={1,1,1};sign[a]=i;sign[b]=j;sign[c]=-1;
            Vertex x=chamfer_vertex(p,half,bevel,a,sign,yaw,color);
            Vertex y=chamfer_vertex(p,half,bevel,b,sign,yaw,color);
            sign[c]=1;
            Vertex z=chamfer_vertex(p,half,bevel,b,sign,yaw,color);
            Vertex w=chamfer_vertex(p,half,bevel,a,sign,yaw,color);
            chamfer_quad(m,x,y,z,w);
        }
    }
    for(int x=-1;x<=1;x+=2) for(int y=-1;y<=1;y+=2) for(int z=-1;z<=1;z+=2) {
        int sign[]={x,y,z};
        chamfer_triangle(m,chamfer_vertex(p,half,bevel,0,sign,yaw,color),
                         chamfer_vertex(p,half,bevel,1,sign,yaw,color),
                         chamfer_vertex(p,half,bevel,2,sign,yaw,color));
    }
}
static Vertex ellip_vertex(Vec3 p, Vec3 r, float yaw, float theta, float phi, Color c) {
    Vec3 n = V3(cosf(theta) * cosf(phi), sinf(phi), sinf(theta) * cosf(phi));
    Vec3 pos = V3(n.x * r.x, n.y * r.y, n.z * r.z);
    Vec3 norm = V3(n.x / fmaxf(.001f, r.x), n.y / fmaxf(.001f, r.y), n.z / fmaxf(.001f, r.z));
    return (Vertex){vadd(p, rotate_y(pos, yaw)), vunit(rotate_y(norm, yaw)), c};
}
static void mesh_ellipsoid_original(Mesh *m, Vec3 p, Vec3 r, float yaw, int sides, int rings, Color c) {
    for (int j = 0; j < rings; j++)
        for (int i = 0; i < sides; i++) {
            float a = LEAF_TAU * i / sides, b = LEAF_TAU * (i + 1) / sides,
                  f = LEAF_PI * j / rings - LEAF_PI * .5f,
                  g = LEAF_PI * (j + 1) / rings - LEAF_PI * .5f;
            Vertex v = ellip_vertex(p, r, yaw, a, f, c), w = ellip_vertex(p, r, yaw, b, f, c),
                   x = ellip_vertex(p, r, yaw, b, g, c), y = ellip_vertex(p, r, yaw, a, g, c);
            mesh_triangle(m, v, y, x);
            mesh_triangle(m, v, x, w);
        }
}
void mesh_ellipsoid(Mesh *m,Vec3 p,Vec3 r,float yaw,int sides,int rings,Color c){
    if(sides<=0||rings<=0)return;
    if(sides>160||rings>160){mesh_ellipsoid_original(m,p,r,yaw,sides,rings,c);return;}
    /* The original emitted four duplicate parametric vertices per quad. Cache
       two rows and exact angular samples; output the same triangles in order. */
    float sin_t[161],cos_t[161],sy=sinf(yaw),cy=cosf(yaw);
    float rx=fmaxf(.001f,r.x),ry=fmaxf(.001f,r.y),rz=fmaxf(.001f,r.z);
    for(int i=0;i<=sides;i++){float angle=LEAF_TAU*i/sides;sin_t[i]=sinf(angle);cos_t[i]=cosf(angle);}
    Vertex row[2][161];
    Vertex *out=mesh_extend(m,(size_t)sides*rings*6);
    if(!out){m->failed=true;return;}
    for(int j=0;j<=rings;j++){
        float angle=LEAF_PI*j/rings-LEAF_PI*.5f,sp=sinf(angle),cp=cosf(angle);
        Vertex *v=row[j&1],*prev=row[(j+1)&1];
        for(int i=0;i<=sides;i++){
            Vec3 n=V3(cos_t[i]*cp,sp,sin_t[i]*cp),pos=V3(n.x*r.x,n.y*r.y,n.z*r.z);
            Vec3 norm=V3(n.x/rx,n.y/ry,n.z/rz);
            v[i]=(Vertex){vadd(p,rotate_y_sc(pos,sy,cy)),vunit(rotate_y_sc(norm,sy,cy)),c};
        }
        if(j)for(int i=0;i<sides;i++){*out++=prev[i];*out++=v[i];*out++=v[i+1];*out++=prev[i];*out++=v[i+1];*out++=prev[i+1];}
    }
}
void mesh_sweep(Mesh *m, const Vec3 *p, const float *r, int n, int sides, Color c) {
    if (n < 2 || sides < 3 || sides > 48 || n > 128)
        return;
    Vec3 frames[128], bins[128];
    for (int j = 0; j < n; j++) {
        Vec3 axis = vunit(vsub(p[j == n - 1 ? j : j + 1], p[j == 0 ? j : j - 1]));
        Vec3 ref = fabsf(axis.y) > .92f ? V3(1, 0, 0) : V3(0, 1, 0);
        if (j > 0) {
            Vec3 q = vsub(frames[j - 1], vmul(axis, vdot(frames[j - 1], axis)));
            frames[j] = vlen(q) > .01f ? vunit(q) : vunit(vcross(axis, ref));
        } else
            frames[j] = vunit(vcross(axis, ref));
        bins[j] = vunit(vcross(axis, frames[j]));
    }
    float cosine[49],sine[49];
    for(int i=0;i<=sides;i++){float angle=LEAF_TAU*i/sides;cosine[i]=cosf(angle);sine[i]=sinf(angle);}
    Vertex row[2][49], cap0[49];
    for(int j=0;j<n;j++){
        Vertex *v=row[j&1],*prev=row[(j+1)&1];
        for(int i=0;i<=sides;i++){Vec3 normal=vadd(vmul(frames[j],cosine[i]),vmul(bins[j],sine[i]));
            v[i]=(Vertex){vadd(p[j],vmul(normal,r[j])),normal,c};}
        if(!j)memcpy(cap0,v,(sides+1)*sizeof(Vertex));
        if(j)for(int i=0;i<sides;i++){
            mesh_triangle(m,prev[i],prev[i+1],v[i+1]);mesh_triangle(m,prev[i],v[i+1],v[i]);
        }
    }
    for(int side=0;side<2;side++){
        int j=side?n-1:0;Vertex *v=side?row[(n-1)&1]:cap0;
        for(int i=0;i<sides;i++)mesh_flat(m,p[j],side?v[i].position:v[i+1].position,side?v[i+1].position:v[i].position,c);
    }
}
void mesh_tube(Mesh *m, Vec3 a, Vec3 b, float ra, float rb, int sides, Color c) {
    Vec3 p[2] = {a, b};
    float r[2] = {ra, rb};
    mesh_sweep(m, p, r, 2, sides, c);
}
void mesh_ring(Mesh *m, Vec3 p, float r, float t, int segments, Color c) {
    for (int i = 0; i < segments; i++) {
        float a = LEAF_TAU * i / segments, b = LEAF_TAU * (i + 1) / segments;
        quad(m, vadd(p, V3(cosf(a) * (r - t), 0, sinf(a) * (r - t))),
             vadd(p, V3(cosf(b) * (r - t), 0, sinf(b) * (r - t))),
             vadd(p, V3(cosf(b) * r, 0, sinf(b) * r)), vadd(p, V3(cosf(a) * r, 0, sinf(a) * r)), c);
    }
}
void mesh_roof(Mesh *m, Vec3 p, float x, float z, float h, float yaw, Color c) {
    Vec3 v[6] = {V3(-x, 0, -z), V3(x, 0, -z), V3(x, 0, z), V3(-x, 0, z), V3(0, h, -z), V3(0, h, z)};
    for (int i = 0; i < 6; i++)
        v[i] = vadd(p, rotate_y(v[i], yaw));
    quad(m, v[0], v[3], v[5], v[4], c);
    quad(m, v[2], v[1], v[4], v[5], shade(c, .92f));
    mesh_flat(m, v[0], v[4], v[1], shade(c, .85f));
    mesh_flat(m, v[3], v[2], v[5], shade(c, .85f));
}
Vec3 model_point(ModelRoot r, Vec3 p) {
    return vadd(r.origin, rotate_y(vmul(p, r.scale), r.yaw));
}
void model_ellipsoid(Mesh *m, ModelRoot r, Vec3 p, Vec3 radii, int d, Color c) {
    mesh_ellipsoid(m, model_point(r, p), vmul(radii, r.scale), r.yaw, d, d / 2, c);
}
void model_bone(Mesh *m, ModelRoot r, Vec3 a, Vec3 b, float ra, float rb, Color c) {
    mesh_tube(m, model_point(r, a), model_point(r, b), ra * r.scale, rb * r.scale, 12, c);
}
Vec3 leaf_ik(Vec3 hip, Vec3 end, float a, float b, Vec3 pole) {
    Vec3 d = vsub(end, hip);
    float len = clampf(vlen(d), fabsf(a - b) + .0001f, a + b - .0001f);
    Vec3 axis = vunit(d), perp = vunit(vsub(pole, vmul(axis, vdot(pole, axis))));
    float forward = (a * a + len * len - b * b) / (2 * len),
          height = sqrtf(fmaxf(0, a * a - forward * forward));
    return vadd(hip, vadd(vmul(axis, forward), vmul(perp, height)));
}
