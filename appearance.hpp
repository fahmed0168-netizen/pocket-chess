#pragma once
#include <array>
namespace chess {
struct BoardStyle {const char* name;unsigned light,dark;};
inline constexpr std::array<BoardStyle,8> boards={{{"Sage",0xeee0be,0x7a9977},{"Slate",0xe0e8e1,0x7e96ad},{"Plum",0xe5dae6,0x8f7c96},{"Walnut",0xf0d0a2,0xa97151},{"Ocean",0xc8e5e6,0x43848b},{"Midnight",0xa8bad3,0x526a91},{"Terracotta",0xf9e1c7,0xb77667},{"Graphite",0xe5e5df,0x777d7d}}};
inline constexpr std::array<const char*,4> pieces={{"Chessnut","Carved","Geometric","Letter tokens"}};
}
