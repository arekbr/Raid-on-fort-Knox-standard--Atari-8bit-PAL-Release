// Four 20 by 18 interiors, one bit per cell, least significant bit first.
#pragma section(wdata, 0)
#pragma data(wdata)

const char md_maps[4 * 45] = {
#embed "../build/mazes.bin"
};

#pragma data(data)
