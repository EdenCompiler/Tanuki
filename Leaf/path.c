#include "path.h"
/* Source nearest-coordinate breaks a tie toward the later lane; crossing
   ties retain the first. Adjacent duplicate points are removed locally. */
int leaf_orthogonal_route(Vec3 start,Vec3 goal,const float *lanes,int nl,const float *crosses,int nc,Vec3 out[5]){
    if(nl<1||nc<1||!out)return 0;
    float sl=lanes[0],gl=lanes[0],row=crosses[0];
    for(int i=1;i<nl;i++){
        if(fabsf(start.x-lanes[i])<=fabsf(start.x-sl))sl=lanes[i];
        if(fabsf(goal.x-lanes[i])<=fabsf(goal.x-gl))gl=lanes[i];
    }
    for(int i=1;i<nc;i++)if(fabsf(crosses[i]-start.z)+fabsf(crosses[i]-goal.z)<fabsf(row-start.z)+fabsf(row-goal.z))row=crosses[i];
    Vec3 points[5];int n=0,count=0;
    points[n++]=V3(sl,0,start.z);
    if(sl!=gl){points[n++]=V3(sl,0,row);points[n++]=V3(gl,0,row);}
    points[n++]=V3(gl,0,goal.z);points[n++]=goal;
    Vec3 last=start;
    for(int i=0;i<n;i++)if(fabsf(points[i].x-last.x)>=.03f||fabsf(points[i].z-last.z)>=.03f){
        out[count++]=points[i];last=points[i];
    }
    return count;
}
Vec3 path_catmull(const Vec3 *p, int n, float t) {
    if (n < 2)
        return n == 1 ? p[0] : V3(0, 0, 0);
    float q = clampf(t, 0, 1) * (n - 1);
    int i = (int)q;
    if (i >= n - 1)
        return p[n - 1];
    float u = q - i, u2 = u * u, u3 = u2 * u;
    Vec3 a = p[i ? i - 1 : i], b = p[i], c = p[i + 1], d = p[i + 2 < n ? i + 2 : i + 1];
    return vmul(vadd(vadd(vmul(b, 2), vmul(vsub(c, a), u)),
                     vadd(vmul(vadd(vsub(vmul(a, 2), vmul(b, 5)), vsub(vmul(c, 4), d)), u2),
                          vmul(vadd(vsub(vmul(b, 3), a), vsub(d, vmul(c, 3))), u3))),
                .5f);
}
bool path_sample(ArcPath *out, const Vec3 *p, int n, int samples) {
    if (n < 2 || samples < 2 || samples > 2048)
        return false;
    out->count = samples;
    out->length = 0;
    for (int k = 0; k < samples; k++) {
        out->points[k] = path_catmull(p, n, (float)k / (samples - 1));
        if (k)
            out->length += vlen(vsub(out->points[k], out->points[k - 1]));
        out->distances[k] = out->length;
    }
    return out->length > 0;
}
Vec3 path_at(const ArcPath *p, float d, Vec3 *direction) {
    if (p->count < 2) {
        if (direction)
            *direction = V3(0, 0, 1);
        return V3(0, 0, 0);
    }
    d = clampf(d, 0, p->length);
    int lo = 0, hi = p->count - 1;
    while (hi - lo > 1) {
        int m = (lo + hi) / 2;
        if (p->distances[m] < d)
            lo = m;
        else
            hi = m;
    }
    float t = (d - p->distances[lo]) / fmaxf(.0001f, p->distances[hi] - p->distances[lo]);
    if (direction)
        *direction = vunit(vsub(p->points[hi], p->points[lo]));
    return vlerp(p->points[lo], p->points[hi], t);
}
