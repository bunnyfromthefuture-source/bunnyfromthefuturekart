//  LBA Kart - swaying balloon logo drawn on top of the menu background
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 3
//  of the License, or (at your option) any later version.

#ifndef HEADER_BALLOON_LOGO_HPP
#define HEADER_BALLOON_LOGO_HPP

#include "guiengine/balloon_physics.hpp"
#include "utils/no_copy.hpp"
#include "utils/singleton.hpp"

#include <rect.h>

namespace irr { namespace video { class ITexture; } }

namespace GUIEngine
{
/** Draws the logo balloon and its tether string over the background image.
 *  Both textures come from the active skin ("balloonLogo" and "balloonString"
 *  elements); skins without them simply get no balloon. */
class BalloonLogo : public Singleton<BalloonLogo>, public NoCopy
{
private:
    BalloonPhysics m_physics;
    uint64_t       m_last_time_ms;
    bool           m_started;

public:
    BalloonLogo();

    /** \param bg_dest where the background image was drawn on screen. */
    void draw(irr::video::ITexture* logo, irr::video::ITexture* string_tex,
              const irr::core::recti& bg_dest);
};   // BalloonLogo

}   // namespace GUIEngine

#endif
