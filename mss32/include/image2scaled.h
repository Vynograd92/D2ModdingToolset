#ifndef IMAGE2SCALED_H
#define IMAGE2SCALED_H

#include <vector>

namespace game {
struct IMqImage2;
struct CMqPoint;
}

namespace hooks {

/** Creates a static, resized copy of a native portrait including its border.
 * The caller retains ownership of source. Returns nullptr if capture is unsupported.
 * Unlike IMqImage2::render's size parameter, this changes pixels, not the crop.
 * Smooth scaling mixes colors of neighbour pixels, except the transparent ones.
 */
game::IMqImage2* createScaledImage(game::IMqImage2* source,
                                 const game::CMqPoint& targetSize,
                                 bool smooth = false);

/**
 * Creates images of several sizes from the same source, nullptr for those that were not created.
 * The slowest part is getting pixels of the source, here it is done only once.
 */
std::vector<game::IMqImage2*> createScaledImages(game::IMqImage2* source,
                                                 const std::vector<game::CMqPoint>& targetSizes,
                                                 bool smooth = false);

} // namespace hooks

#endif // IMAGE2SCALED_H
