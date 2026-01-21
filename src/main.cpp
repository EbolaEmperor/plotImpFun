#include "plotter.h"

#include <cmath>
#include <iostream>
#include <string>

struct Example {
    Relation rel;
    PlotConfig cfg;
};

static Example build_example(const std::string& name) {
    Expr x = var_x();
    Expr y = var_y();

    PlotConfig cfg;
    cfg.width = 512;
    cfg.height = 512;
    cfg.subpixel_depth = 10;
    cfg.subpixel_samples = 5;

    if (name == "circle") {
        Expr f = x * x + y * y - constant(1.0);
        cfg.left = -1.5;
        cfg.right = 1.5;
        cfg.bottom = -1.5;
        cfg.top = 1.5;
        return {{RelOp::Eq, f}, cfg};
    }
    if (name == "disk") {
        Expr f = x * x + y * y - constant(1.0);
        cfg.left = -1.5;
        cfg.right = 1.5;
        cfg.bottom = -1.5;
        cfg.top = 1.5;
        return {{RelOp::Le, f}, cfg};
    }
    if (name == "sine") {
        Expr f = y - sin(x);
        cfg.left = -6.5;
        cfg.right = 6.5;
        cfg.bottom = -2.0;
        cfg.top = 2.0;
        return {{RelOp::Eq, f}, cfg};
    }
    if (name == "lemniscate") {
        Expr f = (x * x + y * y) * (x * x + y * y) - (x * x - y * y);
        cfg.left = -1.5;
        cfg.right = 1.5;
        cfg.bottom = -1.5;
        cfg.top = 1.5;
        return {{RelOp::Eq, f}, cfg};
    }
    if (name == "fig8a") {
        cfg.left = -10.0;
        cfg.right = 10.0;
        cfg.bottom = -10.0;
        cfg.top = 10.0;
        Expr r1 = sqrt(powi(x - constant(4.0), 2) + powi(y, 2));
        Expr r2 = sqrt(powi(x, 2) + powi(y, 2));
        Expr left = (y - constant(5.0)) * cos(constant(4.0) * r1);
        Expr right = x * sin(constant(2.0) * r2);
        Expr f = left - right;
        return {{RelOp::Gt, f}, cfg};
    }
    if (name == "fig8b") {
        cfg.left = -5.0;
        cfg.right = 5.0;
        cfg.bottom = 0.0;
        cfg.top = 10.0;
        Expr alpha = y - x;
        Expr beta = x + y;
        Expr term1 = constant(1.0 / 15.0) * (constant(6.0) - y);
        Expr term2_base = constant(8.0) * powi(x, 2) +
                          constant(4.0) * powi(y - constant(3.0), 2);
        Expr term2 = constant(1.0 / 6400000.0) * powi(term2_base, 3);
        Expr term3 = cos(max(beta * cos(alpha), alpha * cos(beta)));
        Expr term4 = sin(min(beta * sin(alpha), alpha * sin(beta)));
        Expr f = term1 + term2 + term3 - term4;
        return {{RelOp::Lt, f}, cfg};
    }
    if (name == "fig9a") {
        cfg.left = -10.0;
        cfg.right = 10.0;
        cfg.bottom = -10.0;
        cfg.top = 10.0;
        Expr term1 = x * cos(y) * cos(x * y);
        Expr term2 = y * cos(x) * cos(x * y);
        Expr term3 = x * y * cos(x) * cos(y);
        Expr f = pm(pm(term1, term2), term3);
        return {{RelOp::Eq, f}, cfg};
    }
    if (name == "fig9b") {
        cfg.left = 4.0;
        cfg.right = 6.5;
        cfg.bottom = 2.0;
        cfg.top = 4.5;
        Expr left = sin(pm(x, sin(y)) * pm(sin(x), y));
        Expr right = cos(sin(pm(sin(x), cos(y)) * pm(sin(y), cos(x))));
        Expr f = left - right;
        return {{RelOp::Eq, f}, cfg};
    }
    if (name == "fig15a") {
        cfg.width = 1024;
        cfg.height = 1024;
        cfg.subpixel_depth = 28;
        cfg.subpixel_samples = 22;
        cfg.max_set_size = 128;
        cfg.left = -4.7;
        cfg.right = 7.3;
        cfg.bottom = -2.0;
        cfg.top = 10.0;
        Expr sign = sgn(sin(constant(12.0) * (x - y)) *
                        sin(constant(13.0) * x) *
                        sin(constant(14.0) * y));
        Expr radicand = powi(x, 2) + powi(y, 2);
        Expr left = tan(sqrt(radicand) * sign);
        Expr right = max(sin(x * cos(y)), cos(y * sin(x)));
        Expr f = left - right;
        return {{RelOp::Lt, f}, cfg};
    }
    if (name == "fig15b") {
        cfg.width = 1024;
        cfg.height = 1024;
        cfg.subpixel_depth = 20;
        cfg.subpixel_samples = 14;
        cfg.max_set_size = 128;
        cfg.left = -10.0;
        cfg.right = 10.0;
        cfg.bottom = -10.0;
        cfg.top = 10.0;
        Expr sqrt3 = constant(std::sqrt(3.0));
        Expr p = atan2_expr(y, x);
        Expr m1 = median3(cos(constant(8.0) * y),
                          cos(constant(4.0) * (y - sqrt3 * x)),
                          cos(constant(4.0) * (y + sqrt3 * x)));
        Expr m2 = median3(abs(constant(2.0) * x),
                          abs(x - sqrt3 * y),
                          abs(x + sqrt3 * y));
        Expr angle = floor(constant(3.0 / kPi) * p - constant(0.5));
        Expr inner = m1 - cos(angle) - constant(0.1);
        Expr f = max(abs(inner) - constant(0.15), m2 - constant(10.0));
        return {{RelOp::Lt, f}, cfg};
    }

    Expr f = x * x + y * y - constant(1.0);
    cfg.left = -1.5;
    cfg.right = 1.5;
    cfg.bottom = -1.5;
    cfg.top = 1.5;
    return {{RelOp::Eq, f}, cfg};
}

int main(int argc, char** argv) {
    std::string example = (argc > 1) ? argv[1] : "fig8a";
    std::string output = (argc > 2) ? argv[2] : "output.png";

    Example ex = build_example(example);
    Plotter plotter(ex.rel, ex.cfg);
    plotter.render(output);

    std::cout << "Wrote: " << output << std::endl;
    return 0;
}
