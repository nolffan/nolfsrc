// mr_portals.cpp -- portal views: the world's mirrors (docs/world.md part F).
//
// d3d.ren's mirror pass (src/engine/d3d/w28_100256d0_qipni.cpp, 0x10026728)
// in the shape of this core:
//
//   * while portals are live (DrawPortals, and a stencil buffer), the
//     visibility walk does not draw a polygon whose surface is a portal
//     (Surface::m_PortalId not 0x7fff): it records it, up to 32 a frame;
//   * after the chromakeyed objects and before the translucent ones
//     (r_FlushObjectQueues' hook), each recorded mirror (m_PortalId & 0x7fff
//     = 0x7ffe) that faces the camera is drawn: its outline into the
//     stencil buffer, then the world and its objects again from the camera
//     reflected in the mirror's plane, seen through that outline only, with
//     the visibility walk run from the mirror (ViewParams' m_AltVisPos);
//     then, for an "OVERLAY" mirror (the 0x8000 bit), its own texture
//     blended over the reflection;
//   * one level only: what the view through a mirror sees of a mirror is
//     not drawn (the hook is off while it draws);
//   * in a view through a portal, an object is drawn if it is visible and
//     not FLAG2_PORTALINVISIBLE, or not visible and FLAG_PORTALVISIBLE: the
//     player's own model in first person (the game hides it and keeps
//     FLAG_PORTALVISIBLE on it), never the view weapon.
//
// What differs from d3d.ren, for the same picture:
//
//   * the polygons of one mirror surface are one pass (d3d.ren draws the
//     whole reflected world once for each polygon);
//   * the reflected view is clipped at the mirror's plane by a user clip
//     plane, so nothing behind the mirror shows in it (d3d.ren relies on
//     the walk from the mirror's centre, and its narrowed frustum), and
//     its culling frustum is narrowed to the mirror's rectangle on the
//     screen, as d3d.ren's lens is (0x10020d80);
//   * after each mirror its stencil goes back to 0 (d3d.ren leaves it at
//     1, so a second mirror's reflection could also draw in the first
//     one's outline), and its own depth is written (d3d.ren's overlay,
//     drawn with ZFUNC ALWAYS, writes it; all of the game's mirrors are
//     overlay mirrors);
//   * the reflection fills the outline with black first (d3d.ren with the
//     red of the outline's vertices: it shows only where the reflected
//     world leaves a gap);
//   * the screen passes (the global light scale and light add) are not
//     drawn in the reflection: d3d.ren's view through the mirror draws
//     them in the outline, and the main view again over the whole screen,
//     so a mirror gets the tint twice (RETAIL_BUGS.md);
//   * the main view keeps its own visible set: in d3d.ren the view through
//     the mirror empties the object sets (each type's PreFrame,
//     0x10050390) and fills them from the mirror's walk, and the main view
//     then draws its translucent objects from those (RETAIL_BUGS.md).

#include <math.h>

#include "mrscene.h"
#include "mrobjects.h"

#define MR_MAXPORTALS   32              // d3d.ren's table (0x1007b8d0 +0x40, 32 records)
#define MR_PORTAL_NONE  0x7fff          // Surface::m_PortalId: not a portal
#define MR_PORTAL_MIRROR 0x7ffe         // the "Mirror" surface effect's id
#define MR_PORTAL_OVERLAY 0x8000        // "Mirror OVERLAY": the mirror's texture drawn over

struct MRPortal {
    WorldPoly*          m_pPoly;
    WorldModelInstance* m_pWM;          // NULL: the main world's
};
static MRPortal g_Portals[MR_MAXPORTALS];
static uint32_t g_nPortals;
static uint32_t g_nLastRecorded, g_nLastDrawn;  // the last frame's, for RenderCommand mirrors
static uint32_t g_nDrawn;

void mr_BeginPortals(void)
{
    g_nPortals = 0;
    g_nDrawn = 0;
}

// The visibility walk's test (d3d.ren 0x10066d10 and 0x1007aeb4): a portal
// is not drawn as world while portals are live; outside a portal view it
// is recorded for the pass (once, and while there is room).
bool mr_QueuePortal(WorldPoly* pPoly, WorldModelInstance* pWM)
{
    if (!g_Frame.m_bPortalsLive || pPoly->m_pSurface->m_PortalId == MR_PORTAL_NONE)
        return false;
    if (g_Frame.m_bPortalView || g_nPortals >= MR_MAXPORTALS)
        return true;
    for (uint32_t i = 0; i < g_nPortals; i++)
        if (g_Portals[i].m_pPoly == pPoly)
            return true;
    g_Portals[g_nPortals].m_pPoly = pPoly;
    g_Portals[g_nPortals].m_pWM = pWM;
    g_nPortals++;
    return true;
}

// ---- geometry ---------------------------------------------------------------------

static LTVector mr_Xform(const LTMatrix* pM, const LTVector& v)
{
    if (!pM)
        return v;
    const LTMatrix& M = *pM;
    LTVector r;
    r.x = M.m[0][0] * v.x + M.m[0][1] * v.y + M.m[0][2] * v.z + M.m[0][3];
    r.y = M.m[1][0] * v.x + M.m[1][1] * v.y + M.m[1][2] * v.z + M.m[1][3];
    r.z = M.m[2][0] * v.x + M.m[2][1] * v.y + M.m[2][2] * v.z + M.m[2][3];
    return r;
}

static float mr_Dot(const LTVector& a, const LTVector& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// The mirror's plane in the world (TransformPlane, for a world model's).
static void mr_WorldPlane(const MRPortal& p, LTVector* pN, float* pDist)
{
    const LTPlane& P = *p.m_pPoly->m_pSurface->m_pPlane;
    if (!p.m_pWM)
    {
        *pN = P.m_Normal;
        *pDist = P.m_Dist;
        return;
    }
    const LTMatrix& M = p.m_pWM->m_Transform;
    LTVector n = { M.m[0][0] * P.m_Normal.x + M.m[0][1] * P.m_Normal.y + M.m[0][2] * P.m_Normal.z,
                   M.m[1][0] * P.m_Normal.x + M.m[1][1] * P.m_Normal.y + M.m[1][2] * P.m_Normal.z,
                   M.m[2][0] * P.m_Normal.x + M.m[2][1] * P.m_Normal.y + M.m[2][2] * P.m_Normal.z };
    float l = sqrtf(mr_Dot(n, n));
    if (l > 0.0f)
    {
        n.x /= l; n.y /= l; n.z /= l;
    }
    LTVector o = { P.m_Normal.x * P.m_Dist, P.m_Normal.y * P.m_Dist, P.m_Normal.z * P.m_Dist };
    *pN = n;
    *pDist = mr_Dot(n, mr_Xform(&M, o));
}

// The camera-space extent the poly covers on the screen, as tangents
// (x/z, y/z), the poly clipped at the near plane first (d3d.ren's
// 0x1002803c clips and projects it; 0x10020d80 makes the lens of its
// rectangle). False when none of it is on the screen.
struct MRTanRect { float l, r, b, t; };

static bool mr_PolyTanRect(const MRCamera& cam, const MRPortal& p, MRTanRect* pRect)
{
    const LTMatrix* pM = p.m_pWM ? &p.m_pWM->m_Transform : NULL;
    const WorldPoly* pPoly = p.m_pPoly;
    enum { MAXV = 64 };
    LTVector in[MAXV], out[MAXV + 8];
    uint32_t n = pPoly->m_nVerts < MAXV ? pPoly->m_nVerts : MAXV;
    for (uint32_t i = 0; i < n; i++)
    {
        LTVector w = mr_Xform(pM, *pPoly->m_Verts[i].m_pPos);
        LTVector d = { w.x - cam.m_Pos.x, w.y - cam.m_Pos.y, w.z - cam.m_Pos.z };
        // camera space: R's columns are right, up, forward
        in[i].x = cam.m_R[0][0] * d.x + cam.m_R[1][0] * d.y + cam.m_R[2][0] * d.z;
        in[i].y = cam.m_R[0][1] * d.x + cam.m_R[1][1] * d.y + cam.m_R[2][1] * d.z;
        in[i].z = cam.m_R[0][2] * d.x + cam.m_R[1][2] * d.y + cam.m_R[2][2] * d.z;
    }
    // Sutherland-Hodgman against z >= near.
    uint32_t m = 0;
    float fNear = cam.m_fNear;
    for (uint32_t i = 0; i < n && m < MAXV + 8; i++)
    {
        const LTVector& a = in[i];
        const LTVector& b = in[(i + 1) % n];
        bool bA = a.z >= fNear, bB = b.z >= fNear;
        if (bA)
            out[m++] = a;
        if (bA != bB && m < MAXV + 8)
        {
            float t = (fNear - a.z) / (b.z - a.z);
            LTVector c = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, fNear };
            out[m++] = c;
        }
    }
    if (m < 3)
        return false;
    MRTanRect r = { 1e30f, -1e30f, 1e30f, -1e30f };
    for (uint32_t i = 0; i < m; i++)
    {
        float x = out[i].x / out[i].z, y = out[i].y / out[i].z;
        r.l = x < r.l ? x : r.l;
        r.r = x > r.r ? x : r.r;
        r.b = y < r.b ? y : r.b;
        r.t = y > r.t ? y : r.t;
    }
    r.l = r.l < cam.m_fCullL ? cam.m_fCullL : r.l;
    r.r = r.r > cam.m_fCullR ? cam.m_fCullR : r.r;
    r.b = r.b < cam.m_fCullB ? cam.m_fCullB : r.b;
    r.t = r.t > cam.m_fCullT ? cam.m_fCullT : r.t;
    if (r.l >= r.r || r.b >= r.t)
        return false;
    *pRect = r;
    return true;
}

// The pixels a tangent rectangle covers (a pixel's margin round it), inside
// the view.
static void mr_TanRectPixels(const MRCamera& cam, const MRTanRect& r, int* pRect)
{
    float fW = (float)cam.m_nViewW, fH = (float)cam.m_nViewH;
    int x0 = cam.m_nViewX + (int)floorf((r.l / cam.m_fTanX * 0.5f + 0.5f) * fW) - 1;
    int x1 = cam.m_nViewX + (int)ceilf((r.r / cam.m_fTanX * 0.5f + 0.5f) * fW) + 1;
    int y0 = cam.m_nViewY + (int)floorf((0.5f - r.t / cam.m_fTanY * 0.5f) * fH) - 1;
    int y1 = cam.m_nViewY + (int)ceilf((0.5f - r.b / cam.m_fTanY * 0.5f) * fH) + 1;
    x0 = x0 < cam.m_nViewX ? cam.m_nViewX : x0;
    y0 = y0 < cam.m_nViewY ? cam.m_nViewY : y0;
    x1 = x1 > cam.m_nViewX + cam.m_nViewW ? cam.m_nViewX + cam.m_nViewW : x1;
    y1 = y1 > cam.m_nViewY + cam.m_nViewH ? cam.m_nViewY + cam.m_nViewH : y1;
    pRect[0] = x0;
    pRect[1] = y0;
    pRect[2] = x1 > x0 ? x1 - x0 : 0;
    pRect[3] = y1 > y0 ? y1 - y0 : 0;
}

// The poly as a fan, in its BSP's space (the caller has the world model's
// matrix loaded), with its base texture's coordinates when pTex is given.
static void mr_PortalFan(const WorldPoly* pPoly, const MRTexture* pTex)
{
    float fU = pTex ? pTex->m_fUMul : 0.0f, fV = pTex ? pTex->m_fVMul : 0.0f;
    rd_Begin(RD_TRIANGLE_FAN);
    for (uint32_t v = 0; v < pPoly->m_nVerts; v++)
    {
        const WorldPolyVertex& vert = pPoly->m_Verts[v];
        if (pTex)
            rd_TexCoord2f(vert.m_U * fU, vert.m_V * fV);
        rd_Vertex3fv(&vert.m_pPos->x);
    }
    rd_End();
}

// Every poly of a mirror (the records [nFrom, nTo) of one surface), with
// the main camera.
static void mr_PortalPolys(const MRPortal* pRecs, uint32_t nCount, const MRTexture* pTex)
{
    for (uint32_t i = 0; i < nCount; i++)
    {
        if (pRecs[i].m_pWM)
        {
            rd_PushMatrix();
            mr_MultMatrix(pRecs[i].m_pWM->m_Transform);
        }
        mr_PortalFan(pRecs[i].m_pPoly, pTex);
        if (pRecs[i].m_pWM)
            rd_PopMatrix();
    }
}

// ---- the pass -----------------------------------------------------------------------

// The camera reflected in the plane N.x = fDist: its place, and its axes
// (camera -> world) reflected; d3d.ren's mReflect * mCam
// (SetupReflectionMatrix, src/LT2/sdk/inc/ltmatrix.h). A reflected view
// turns the screen's winding over: the caller flips the culled face.
static void mr_ReflectCamera(MRCamera* pCam, const LTVector& N, float fDist)
{
    float k = 2.0f * (mr_Dot(N, pCam->m_Pos) - fDist);
    pCam->m_Pos.x -= N.x * k;
    pCam->m_Pos.y -= N.y * k;
    pCam->m_Pos.z -= N.z * k;
    for (int c = 0; c < 3; c++)
    {
        float d = 2.0f * (N.x * pCam->m_R[0][c] + N.y * pCam->m_R[1][c] + N.z * pCam->m_R[2][c]);
        pCam->m_R[0][c] -= N.x * d;
        pCam->m_R[1][c] -= N.y * d;
        pCam->m_R[2][c] -= N.z * d;
    }
}

static void mr_DrawMirror(const MRPortal* pRecs, uint32_t nCount)
{
    const MRPortal& first = pRecs[0];
    LTVector N;
    float fDist;
    mr_WorldPlane(first, &N, &fDist);
    const MRCamera& cam = g_Frame.m_Cam;
    // 0x10026840: only a mirror the camera is in front of.
    if (mr_Dot(N, cam.m_Pos) - fDist <= 0.01f)
        return;

    // Where its polys are on the screen.
    MRTanRect rect = { 0, 0, 0, 0 };
    bool bAny = false;
    for (uint32_t i = 0; i < nCount; i++)
    {
        MRTanRect r;
        if (!mr_PolyTanRect(cam, pRecs[i], &r))
            continue;
        if (!bAny)
            rect = r;
        else
        {
            rect.l = r.l < rect.l ? r.l : rect.l;
            rect.r = r.r > rect.r ? r.r : rect.r;
            rect.b = r.b < rect.b ? r.b : rect.b;
            rect.t = r.t > rect.t ? r.t : rect.t;
        }
        bAny = true;
    }
    if (!bAny)
        return;
    int pix[4];
    mr_TanRectPixels(cam, rect, pix);
    if (pix[2] <= 0 || pix[3] <= 0)
        return;
    g_nDrawn++;

    Surface* pSurf = first.m_pPoly->m_pSurface;
    MRTexture* pTex = (pSurf->m_PortalId & MR_PORTAL_OVERLAY) ? mr_SurfaceTexture(pSurf) : NULL;

    rd_PushAttrib(RD_ATTR_ALL);
    rd_Disable(RD_BLEND);
    rd_Disable(RD_ALPHA_TEST);
    rd_Disable(RD_TEXTURE_2D);
    rd_Disable(RD_FOG);
    mr_ForgetBindings();

    // The visible part of the outline into the stencil buffer, depth-tested
    // (d3d.ren: STENCILFUNC ALWAYS, STENCILPASS REPLACE, ref 1, and the
    // flat poly 0x1002803c; the Mac's r_ReallyDrawFlatPoly2).
    rd_Enable(RD_STENCIL_TEST);
    rd_StencilFunc(RD_STENCIL_ALWAYS, 1);
    rd_StencilOp(RD_STENCIL_REPLACE);
    rd_ColorMask(false);
    rd_DepthMask(false);
    rd_DepthFunc(RD_LEQUAL);
    mr_PortalPolys(pRecs, nCount, NULL);

    // There, the depth buffer to the far plane and the colour to black
    // (d3d.ren draws the outline again at the far depth, ZFUNC ALWAYS,
    // STENCILFUNC EQUAL).
    rd_StencilFunc(RD_STENCIL_EQUAL, 1);
    rd_StencilOp(RD_STENCIL_KEEP);
    rd_ColorMask(true);
    rd_DepthMask(true);
    rd_DepthFunc(RD_ALWAYS);
    rd_DepthRange(1.0f, 1.0f);
    rd_Color4ub(0, 0, 0, 255);
    mr_PortalPolys(pRecs, nCount, NULL);
    rd_DepthFunc(RD_LEQUAL);

    // The reflected view, through the outline only (0x10027bf5..0x10027d56).
    MRFrame saved = g_Frame;
    mr_SwapObjects();
    MRCamera& view = g_Frame.m_Cam;
    mr_ReflectCamera(&view, N, fDist);
    // A point of the mirror's plane is where it was in the camera's own
    // space (R' = M R, and Refl(p) = p there), so the mirror's rectangle
    // bounds the reflected view as it is.
    view.m_fCullL = rect.l;
    view.m_fCullR = rect.r;
    view.m_fCullB = rect.b;
    view.m_fCullT = rect.t;
    mr_SetupFrustum(&view);
    g_Frame.m_bPortalView = true;
    // The walk from the mirror (m_AltVisPos, 0x10027cdc: the poly's centre),
    // a unit in front of it so that its leaf is the mirror's side.
    LTVector c = mr_Xform(first.m_pWM ? &first.m_pWM->m_Transform : NULL, first.m_pPoly->m_Center);
    g_Frame.m_vVisPos.x = c.x + N.x;
    g_Frame.m_vVisPos.y = c.y + N.y;
    g_Frame.m_vVisPos.z = c.z + N.z;
    g_Frame.m_bClipPlane = true;
    g_Frame.m_ClipPlane.m_Normal = N;
    g_Frame.m_ClipPlane.m_Dist = fDist;
    // PortalLightmap 0: the reflected world without its lightmaps (0x10027d32).
    if (!cvi(CV_PortalLightmap))
        g_Frame.m_bLightmaps = false;

    rd_Enable(RD_SCISSOR_TEST);
    rd_Scissor(pix[0], pix[1], pix[2], pix[3]);
    rd_FrontFaceFlip(true);
    mr_FullDrawScene();
    rd_ClipPlane(NULL);
    rd_FrontFaceFlip(false);
    rd_Disable(RD_SCISSOR_TEST);

    uint16_t nWorldCode = g_Frame.m_WorldFrameCode;
    uint32_t nObjectCode = g_Frame.m_ObjectFrameCode;
    g_Frame = saved;
    g_Frame.m_WorldFrameCode = nWorldCode;
    g_Frame.m_ObjectFrameCode = nObjectCode;
    mr_SwapObjects();
    mr_LoadCamera(&g_Frame.m_Cam);

    // The mirror's own depth over the reflection's, and the stencil back
    // to 0 for the next mirror.
    rd_Disable(RD_BLEND);
    rd_Disable(RD_ALPHA_TEST);
    rd_Disable(RD_FOG);
    rd_Disable(RD_TEXTURE_2D);
    mr_ForgetBindings();
    rd_StencilFunc(RD_STENCIL_EQUAL, 1);
    rd_StencilOp(RD_STENCIL_ZERO);
    rd_ColorMask(false);
    rd_DepthMask(true);
    rd_DepthFunc(RD_ALWAYS);
    mr_PortalPolys(pRecs, nCount, NULL);
    rd_ColorMask(true);
    rd_Disable(RD_STENCIL_TEST);

    // An overlay mirror: its texture over the reflection, blended by its
    // alpha, white, fogged as the world (0x100299a8).
    if (pTex)
    {
        rd_DepthFunc(RD_LEQUAL);
        rd_DepthMask(false);
        rd_Enable(RD_BLEND);
        rd_BlendFunc(RD_SRC_ALPHA, RD_ONE_MINUS_SRC_ALPHA);
        if (g_Frame.m_bFog)
            rd_Enable(RD_FOG);
        rd_TexEnv(RD_ENV_MODULATE);
        mr_SetBaseTexture(pTex);
        rd_Color4ub(255, 255, 255, 255);
        mr_PortalPolys(pRecs, nCount, pTex);
    }
    mr_ForgetBindings();
    rd_PopAttrib();
}

// r_FlushObjectQueues' hook (0x1002b0c0): every recorded mirror, one surface
// at a time.
void mr_DrawPortals(void)
{
    if (!g_nPortals || g_Frame.m_bPortalView)
        return;
    MRPortal recs[MR_MAXPORTALS];
    uint32_t n = g_nPortals;
    memcpy(recs, g_Portals, n * sizeof(MRPortal));
    g_nPortals = 0;
    g_nLastRecorded = n;
    bool done[MR_MAXPORTALS] = { false };
    for (uint32_t i = 0; i < n; i++)
    {
        if (done[i])
            continue;
        Surface* pSurf = recs[i].m_pPoly->m_pSurface;
        // Only mirrors: another portal is recorded and not drawn
        // (0x100267cd).
        if ((pSurf->m_PortalId & 0x7fff) != MR_PORTAL_MIRROR || !pSurf->m_pPlane)
            continue;
        MRPortal group[MR_MAXPORTALS];
        uint32_t nGroup = 0;
        for (uint32_t j = i; j < n; j++)
            if (!done[j] && recs[j].m_pPoly->m_pSurface == pSurf && recs[j].m_pWM == recs[i].m_pWM)
            {
                group[nGroup++] = recs[j];
                done[j] = true;
            }
        mr_DrawMirror(group, nGroup);
    }
    g_nLastDrawn = g_nDrawn;
}

// RenderCommand mirrors: where the world's portal surfaces are, for finding
// them (a BSP's coordinates: a world model's are its own).
void mr_ListPortals(MainWorld* pWorld, void (*pPrint)(const char* pFormat, ...))
{
    uint32_t nFound = 0;
    for (uint32_t w = 0; pWorld && w < pWorld->m_Worlds.m_nElements; w++)
    {
        WorldData* pData = mw_World(pWorld, w);
        WorldBsp* pBsp = pData ? pData->m_pWorldBsp : NULL;
        if (!pBsp)
            continue;
        for (uint32_t i = 0; i < pBsp->m_nPolies; i++)
        {
            WorldPoly* pPoly = pBsp->m_Polies[i];
            Surface* pSurf = pPoly ? pPoly->m_pSurface : NULL;
            if (!pSurf || pSurf->m_PortalId == MR_PORTAL_NONE || !pSurf->m_pPlane)
                continue;
            const LTVector& c = pPoly->m_Center;
            const LTVector& n = pSurf->m_pPlane->m_Normal;
            pPrint("%s (flags %x): %s poly %u at %.1f %.1f %.1f, radius %.1f, facing %.2f %.2f %.2f",
                   pBsp->m_WorldName, pBsp->m_WorldInfoFlags,
                   (pSurf->m_PortalId & 0x7fff) == MR_PORTAL_MIRROR
                       ? ((pSurf->m_PortalId & MR_PORTAL_OVERLAY) ? "mirror (overlay)" : "mirror")
                       : "portal",
                   i, c.x, c.y, c.z, pPoly->m_Radius, n.x, n.y, n.z);
            nFound++;
        }
    }
    pPrint("%u portal polys; the last frame with any recorded %u in view and drew %u mirrors", nFound,
           g_nLastRecorded, g_nLastDrawn);
}
