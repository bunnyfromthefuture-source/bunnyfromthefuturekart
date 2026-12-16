//  LBA Kart - tethered helium-balloon logo physics (no engine dependencies)
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef HEADER_BALLOON_PHYSICS_HPP
#define HEADER_BALLOON_PHYSICS_HPP

#include <cmath>
#include <utility>
#include <vector>

namespace GUIEngine
{
/** The balloon pulls its string taut, so it behaves like a pendulum standing
 *  on its anchor: buoyancy restores it, wind pushes it, air drag damps it.
 *  The string bows slightly against its own motion and the wind (two soft
 *  modes), and the logo leans with the end of the string with a small lag.
 *  All lengths are in "design pixels" of the 1794x1115 background image;
 *  times are seconds. Values were tuned with the HTML preview.
 */
struct BalloonPhysics
{
    // ---- tunables (the approved preview values)
    float m_wind      = 1.60f;     // wind strength multiplier
    float m_damping   = 1.15f;     // air damping, 1/s
    float m_buoyancy  = 560.0f;    // string pull, px/s^2
    float m_length    = 980.0f;    // string length from the off-screen anchor to the knot

    // ---- state
    double m_time = 12.0;
    float  m_theta = 0, m_theta_v = 0;          // string angle from vertical
    float  m_phi = 0, m_phi_v = 0;              // logo lean
    float  m_b1 = 0, m_b1_v = 0, m_b2 = 0, m_b2_v = 0;   // string bow modes
    double m_accum = 0;

    static float gust(double t, float ph)
    {
        const float tau = 6.2831853f;
        return 0.55f * std::sin(tau * (float)std::fmod(t, 9.1) / 9.1f + ph)
             + 0.30f * std::sin(tau * (float)std::fmod(t, 14.3) / 14.3f + 1.3f + ph * 0.7f)
             + 0.15f * std::sin(tau * (float)std::fmod(t, 5.3) / 5.3f + 2.1f + ph * 1.3f);
    }

    void step(float h)
    {
        m_time += h;
        const float t = (float)m_time;
        const float w = 32.0f * m_wind * gust(m_time, 0.0f)
                      * (1.0f + 0.15f * std::sin(t * 0.37f));
        const float acc = -(m_buoyancy / m_length) * std::sin(m_theta)
                        - m_damping * m_theta_v
                        + (w / m_length) * std::cos(m_theta);
        m_theta_v += acc * h;
        m_theta   += m_theta_v * h;

        const float tip_speed = m_length * m_theta_v;           // lateral px/s
        const float r  = m_wind * gust(m_time, 0.9f);
        const float t1 = -0.16f * tip_speed + 6.0f * r;
        const float t2 = -0.05f * tip_speed * std::cos(t * 0.8f)
                       + 2.5f * m_wind * gust(m_time, 2.4f);
        m_b1_v += (-30.0f * (m_b1 - t1) - 5.5f * m_b1_v) * h;  m_b1 += m_b1_v * h;
        m_b2_v += (-90.0f * (m_b2 - t2) - 7.0f * m_b2_v) * h;  m_b2 += m_b2_v * h;

        const float target = m_theta * 0.92f;
        m_phi_v += (-16.0f * (m_phi - target) - 4.2f * m_phi_v) * h;
        m_phi   += m_phi_v * h;
    }

    /** Advances by dt seconds using a fixed 1/120 s step. */
    void advance(float dt)
    {
        if (dt > 0.05f) dt = 0.05f;
        m_accum += dt;
        const float h = 1.0f / 120.0f;
        while (m_accum >= h) { step(h); m_accum -= h; }
    }

    /** Runs the simulation for a while so the first frame is already moving. */
    void warmUp(float seconds = 20.0f)
    {
        for (int i = 0; i < (int)(seconds * 120); i++) step(1.0f / 120.0f);
    }

    typedef std::pair<float, float> Point;

    /** Tip (knot) position and the string polyline, in design pixels.
     *  \param anchor_x,anchor_y The off-screen point the string is tied to. */
    Point tip(float anchor_x, float anchor_y) const
    {
        return Point(anchor_x + m_length * std::sin(m_theta),
                     anchor_y - m_length * std::cos(m_theta));
    }

    std::vector<Point> stringPoints(float anchor_x, float anchor_y, int n = 40) const
    {
        std::vector<Point> pts;
        const Point tp = tip(anchor_x, anchor_y);
        const float nx = std::cos(m_theta), ny = std::sin(m_theta);   // chord normal
        for (int i = 0; i <= n; i++)
        {
            const float f = (float)i / n;
            const float o = m_b1 * std::sin(3.14159265f * f)
                          + m_b2 * std::sin(6.2831853f * f);
            pts.push_back(Point(anchor_x + (tp.first  - anchor_x) * f + nx * o,
                                anchor_y + (tp.second - anchor_y) * f + ny * o));
        }
        return pts;
    }
};   // BalloonPhysics

}   // namespace GUIEngine

#endif
