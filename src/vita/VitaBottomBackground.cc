#include "VitaBottomBackground.h"

#include "UILayout.h"
#include "VSurface.h"

#include <algorithm>
#include <cstdio>

namespace {

constexpr int IMAGE_WIDTH = 960;

struct BackgroundImage
{
	char const* path;
	int height;
};

constexpr BackgroundImage MERC_PANEL_IMAGE  = { "app0:vita/bottom_bg.rgb565",       140 };
constexpr BackgroundImage SQUAD_PANEL_IMAGE = { "app0:vita/bottom_bg_squad.rgb565", 120 };

SGPVSurface* LoadImageKeptForAppLifetime(BackgroundImage const& image)
{
	FILE* const f = std::fopen(image.path, "rb");
	if (!f) return nullptr;
	SGPVSurface* const surface = AddVideoSurface(IMAGE_WIDTH, image.height, 16);
	bool ok = true;
	{
		SGPVSurface::Lock lock(surface);
		UINT8* const pixels = lock.Buffer<UINT8>();
		for (int y = 0; ok && y < image.height; ++y)
		{
			ok = std::fread(pixels + y * lock.Pitch(), 2, IMAGE_WIDTH, f) == size_t(IMAGE_WIDTH);
		}
	}
	std::fclose(f);
	if (ok) return surface;
	DeleteVideoSurface(surface);
	return nullptr;
}

SGPVSurface* MercPanelImage()
{
	static SGPVSurface* const image = LoadImageKeptForAppLifetime(MERC_PANEL_IMAGE);
	return image;
}

SGPVSurface* SquadPanelImage()
{
	static SGPVSurface* const image = LoadImageKeptForAppLifetime(SQUAD_PANEL_IMAGE);
	return image;
}

struct ChosenImage
{
	SGPVSurface* surface;
	int height;
};

ChosenImage ImageForHeight(int height)
{
	if (height == SQUAD_PANEL_IMAGE.height && SquadPanelImage()) return { SquadPanelImage(), SQUAD_PANEL_IMAGE.height };
	return { MercPanelImage(), MERC_PANEL_IMAGE.height };
}

void BlitColumns(SGPVSurface* dst, SGPVSurface* src, int dstX, int srcX, int width, int dstY, int srcY, int height)
{
	if (width <= 0 || height <= 0) return;
	SGPBox const rect = { UINT16(srcX), UINT16(srcY), UINT16(width), UINT16(height) };
	BltVideoSurface(dst, src, dstX, dstY, &rect);
}

}

bool VitaBottomBackground_DrawSides(SGPVSurface* dst, int leftWidth, int rightX, int topY)
{
	int const areaHeight = SCREEN_HEIGHT - topY;
	ChosenImage const image = ImageForHeight(areaHeight);
	if (!image.surface) return false;
	int const shown = std::min(areaHeight, image.height);
	int const srcY  = image.height - shown;
	int const dstY  = SCREEN_HEIGHT - shown;
	int const rightWidth = std::min(SCREEN_WIDTH - rightX, IMAGE_WIDTH);
	BlitColumns(dst, image.surface, 0, 0, std::min(leftWidth, IMAGE_WIDTH), dstY, srcY, shown);
	BlitColumns(dst, image.surface, rightX, IMAGE_WIDTH - rightWidth, rightWidth, dstY, srcY, shown);
	return true;
}
