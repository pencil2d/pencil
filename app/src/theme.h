/*

Vibe2D - Traditional Animation Software
Copyright (C) 2005-2007 Patrick Corrieri & Pascal Naidon
Copyright (C) 2012-2020 Matthew Chiawen Chang

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; version 2 of the License.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

*/
#ifndef THEME_H
#define THEME_H

namespace Theme
{

/**
 * Applies the application color theme at runtime.
 *
 * @param darkMode True to apply the dark palette, false to restore the
 *                 original system/light appearance.
 */
void apply(bool darkMode);

/**
 * Returns whether the dark theme is currently applied.
 */
bool isDarkMode();

} // namespace Theme

#endif // THEME_H
