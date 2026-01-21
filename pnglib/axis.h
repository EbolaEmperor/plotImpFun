#pragma once

#include <iostream>

struct Pix{
    int x, y;
};

class Cordinate{
public:
    double x, y;
    Cordinate(): x(0), y(0) {}
    Cordinate(const double &x, const double &y): x(x), y(y) {}
    Cordinate(const Cordinate& rhs): x(rhs.x), y(rhs.y) {}
    Cordinate& operator = (const Cordinate& rhs){
        x = rhs.x; y = rhs.y;
        return *this;
    }
};

class axis
{
private:
    int winWidth, winHeight;
    Cordinate center;
    double diam;

public:
    axis();
    axis(const Cordinate &, const double &);
    axis(const int &, const int &, const Cordinate &, const double &);
    int getWinWidth() const;
    int getWinHeight() const;
    Cordinate pix2cord(const Pix &p) const;
    Pix cord2pix(const Cordinate &c) const;
};

axis::axis()
{
    winWidth = 1920;
    winHeight = 1080;
    diam = 5.0;
}

axis::axis(const Cordinate &c, const double &d)
{
    winWidth = 1920;
    winHeight = 1080;
    center = c;
    diam = d;
}

axis::axis(const int &w, const int &h, const Cordinate &c, const double &d)
{
    winWidth = w;
    winHeight = h;
    center = c;
    diam = d;
}

Pix axis::cord2pix(const Cordinate &c) const
{
    Pix centerPix = (Pix){winHeight/2, winWidth/2};
    Pix result;
    int maxLength = std::max(winHeight, winWidth);
    result.y = (int)((c.x - center.x) / diam * maxLength) + centerPix.y;
    result.x = centerPix.x - (int)((c.y - center.y) / diam * maxLength);
    return result;
}

Cordinate axis::pix2cord(const Pix &p) const
{
    Pix centerPix = (Pix){winHeight/2, winWidth/2};
    Cordinate result;
    double maxLength(std::max(winHeight, winWidth));
    result.x = double(p.y-centerPix.y) / maxLength * diam + center.x;
    result.y = double(centerPix.x-p.x) / maxLength * diam + center.y;
    return result;
}

int axis::getWinWidth() const
{
    return winWidth;
}

int axis::getWinHeight() const
{
    return winHeight;
}