//  SuperTuxKart - a fun racing game with go-kart
//  Copyright (C) 2009-2015 Marianne Gagnon
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

#include "guiengine/balloon_logo.hpp"

#include "graphics/2dutils.hpp"
#include "graphics/irr_driver.hpp"
#include "utils/time.hpp"

#include <algorithm>
#include <cmath>

#include <ITexture.h>
#include <SColor.h>

using namespace irr;

namespace GUIEngine
{
// Layout in "design pixels" of the 1794x1115 background (taken from the mockup):
// logo left/top/width, and where on the logo image the strings are knotted.
static const float LOGO_X = 645.0f, LOGO_Y = 26.0f, LOGO_W = 502.0f;
static const float KNOT_U = 0.505f, KNOT_V = 655.0f / 698.0f;
static const float DESIGN_W = 1794.0f;

BalloonLogo::BalloonLogo() : m_last_time_ms(0), m_started(false)
{
    m_physics.warmUp();
}   // BalloonLogo

// ----------------------------------------------------------------------------
void BalloonLogo::draw(video::ITexture* logo, video::ITexture* string_tex,
                       const core::recti& bg_dest)
{
#ifndef SERVER_ONLY
    if (logo == NULL || string_tex == NULL) return;

    // ---- time step
    const uint64_t now = StkTime::getMonoTimeMs();
    float dt = m_started ? (float)(now - m_last_time_ms) / 1000.0f : 0.0f;
    m_last_time_ms = now;
    m_started = true;
    m_physics.advance(dt);

    // ---- design space -> screen. The balloon follows the background's scale
    // and horizontal position; when the screen is so wide that the top of the
    // background is cropped, it stays pinned to the top of the screen instead.
    const float s  = bg_dest.getWidth() / DESIGN_W;
    const float ox = (float)bg_dest.UpperLeftCorner.X;
    const float oy = (float)std::max(bg_dest.UpperLeftCorner.Y, 0);
    auto X = [&](float x) { return ox + x * s; };
    auto Y = [&](float y) { return oy + y * s; };

    const float logo_h = LOGO_W * (float)logo->getSize().Height
                                / (float)logo->getSize().Width;
    const float knot_x = LOGO_X + KNOT_U * LOGO_W;
    const float knot_y = LOGO_Y + KNOT_V * logo_h;
    const float anchor_x = knot_x;
    const float anchor_y = knot_y + m_physics.m_length;

    const std::vector<BalloonPhysics::Point> pts =
                                    m_physics.stringPoints(anchor_x, anchor_y);

    // ---- the string, drawn as short textured quads (shadow first)
    const core::recti str_src(0, 0, (s32)string_tex->getSize().Width,
                                    (s32)string_tex->getSize().Height);
    const float thick = std::max(3.2f, 4.0f * s);
    for (int pass = 0; pass < 2; pass++)
    {
        const float sx = (pass == 0) ? 2.2f * s : 0.0f;
        const float sy = (pass == 0) ? 2.5f * s : 0.0f;
        const video::SColor col = (pass == 0) ? video::SColor(95, 40, 30, 60)
                                              : video::SColor(255, 236, 234, 242);
        for (size_t i = 0; i + 1 < pts.size(); i++)
        {
            const float x0 = X(pts[i].first) + sx,     y0 = Y(pts[i].second) + sy;
            const float x1 = X(pts[i + 1].first) + sx, y1 = Y(pts[i + 1].second) + sy;
            const float vx = x1 - x0, vy = y1 - y0;
            const float len = std::sqrt(vx * vx + vy * vy) + 1.5f;
            const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
            const core::recti dest((s32)std::lround(cx - thick * 0.5f),
                                   (s32)std::lround(cy - len * 0.5f),
                                   (s32)std::lround(cx + thick * 0.5f),
                                   (s32)std::lround(cy + len * 0.5f));
            draw2DImageRotationColor(string_tex, dest, str_src, NULL,
                                     std::atan2(-vx, vy), col);
        }
    }

    // ---- the logo, rotated about its knot which sits on the end of the string
    const BalloonPhysics::Point tp = m_physics.tip(anchor_x, anchor_y);
    const float phi = m_physics.m_phi;
    const float dx = (LOGO_X + LOGO_W * 0.5f) - knot_x;      // knot -> logo centre
    const float dy = (LOGO_Y + logo_h * 0.5f) - knot_y;
    const float c = std::cos(phi), sn = std::sin(phi);
    const float ccx = X(tp.first  + dx * c - dy * sn);
    const float ccy = Y(tp.second + dx * sn + dy * c);
    const float hw = LOGO_W * s * 0.5f, hh = logo_h * s * 0.5f;
    const core::recti dest((s32)std::lround(ccx - hw), (s32)std::lround(ccy - hh),
                           (s32)std::lround(ccx + hw), (s32)std::lround(ccy + hh));
    draw2DImageRotationColor(logo, dest,
        core::recti(0, 0, (s32)logo->getSize().Width, (s32)logo->getSize().Height),
        NULL, phi, video::SColor(255, 255, 255, 255));
#endif
}   // draw

}   // namespace GUIEngine
