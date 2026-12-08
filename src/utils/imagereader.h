#pragma once

#include "utils/rgba.h"
#include <QString>
#include <QImage>
#include <vector>
#include <iostream>

struct TextureImage {
    std::vector<RGBA> data;
    int width;
    int height;
};

struct Image {
    RGBA* data;
    int width;
    int height;
};

Image* loadImageFromFile(std::string file);
