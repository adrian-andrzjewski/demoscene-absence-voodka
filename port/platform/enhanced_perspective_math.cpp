#include "enhanced_perspective_math.h"

#include <emmintrin.h>

#include <limits>

namespace voodka {
namespace enhanced {
namespace perspective {

PerspectiveUv perspectiveUvLane(const voodka::PerspectiveUvPair& pair,
                                size_t lane) {
    return {pair.u[lane], pair.v[lane], pair.dudx[lane], pair.dvdx[lane],
            pair.dudy[lane], pair.dvdy[lane], pair.inverseQ[lane]};
}

bool recoverPerspectiveUv(double q, double uOverQ, double vOverQ,
                          double dqdx, double dqdy,
                          double duOverQdx, double duOverQdy,
                          double dvOverQdx, double dvOverQdy,
                          PerspectiveUv& result) {
    if (!(q > 0.0) || !std::isfinite(q)) return false;
    const double inverseQ = 1.0 / q;
    result.u = uOverQ * inverseQ;
    result.v = vOverQ * inverseQ;
    result.dudx = (duOverQdx - result.u * dqdx) * inverseQ;
    result.dvdx = (dvOverQdx - result.v * dqdx) * inverseQ;
    result.dudy = (duOverQdy - result.u * dqdy) * inverseQ;
    result.dvdy = (dvOverQdy - result.v * dqdy) * inverseQ;
    result.inverseQ = inverseQ;
    return std::isfinite(result.u) && std::isfinite(result.v) &&
           std::isfinite(result.dudx) && std::isfinite(result.dvdx) &&
           std::isfinite(result.dudy) && std::isfinite(result.dvdy);
}

MipLodSelection selectTrilinearMipLevels(const PerspectiveUv& footprint,
                                         uint32_t maxLevel) {
    const double xx = footprint.dudx * footprint.dudx +
                      footprint.dvdx * footprint.dvdx;
    const double yy = footprint.dudy * footprint.dudy +
                      footprint.dvdy * footprint.dvdy;
    const double xy = footprint.dudx * footprint.dudy +
                      footprint.dvdx * footprint.dvdy;
    const double majorSquared = 0.5 * (
        xx + yy + std::hypot(xx - yy, 2.0 * xy));
    const double rho = std::sqrt(std::max(0.0, majorSquared));
    if (!std::isfinite(rho)) return {};

    const double lod = std::clamp(std::log2(std::max(rho, 1.0)),
                                  0.0, static_cast<double>(maxLevel));
    uint32_t lowerLevel = static_cast<uint32_t>(std::floor(lod));
    uint32_t weightQ12 = static_cast<uint32_t>(std::lround(
        (lod - lowerLevel) * kLodWeightScale));
    if (weightQ12 == kLodWeightScale && lowerLevel < maxLevel) {
        ++lowerLevel;
        weightQ12 = 0;
    }
    return {lowerLevel,
            weightQ12 == 0 ? lowerLevel : std::min(lowerLevel + 1, maxLevel),
            weightQ12,
            true};
}

TextureFootprint analyzeTextureFootprint(const PerspectiveUv& footprint) {
    const double uu = footprint.dudx * footprint.dudx +
                      footprint.dudy * footprint.dudy;
    const double vv = footprint.dvdx * footprint.dvdx +
                      footprint.dvdy * footprint.dvdy;
    const double uv = footprint.dudx * footprint.dvdx +
                      footprint.dudy * footprint.dvdy;
    const double majorSquared = 0.5 * (
        uu + vv + std::hypot(uu - vv, 2.0 * uv));
    if (!std::isfinite(majorSquared) || majorSquared < 0.0) return {};

    TextureFootprint result{};
    result.major = std::sqrt(majorSquared);
    if (result.major > 0.0) {
        const double determinant =
            footprint.dudx * footprint.dvdy -
            footprint.dudy * footprint.dvdx;
        result.minor = std::abs(determinant) / result.major;
    }
    const double eigenvectorU = majorSquared - vv;
    const double eigenvectorV = uv;
    const double eigenvectorLength = std::hypot(eigenvectorU, eigenvectorV);
    if (eigenvectorLength > std::numeric_limits<double>::epsilon() &&
        std::isfinite(eigenvectorLength)) {
        result.majorU = eigenvectorU / eigenvectorLength;
        result.majorV = eigenvectorV / eigenvectorLength;
    } else if (uu < vv) {
        result.majorU = 0.0;
        result.majorV = 1.0;
    }
    if (result.majorU < 0.0 ||
        (result.majorU == 0.0 && result.majorV < 0.0)) {
        result.majorU = -result.majorU;
        result.majorV = -result.majorV;
    }
    result.valid = std::isfinite(result.major) &&
                   std::isfinite(result.minor) &&
                   std::isfinite(result.majorU) &&
                   std::isfinite(result.majorV);
    return result;
}

void selectTrilinearMipLevelsPair(const PerspectiveUv pair[2],
                                  uint32_t maxLevel,
                                  MipLodSelection result[2]) {
    const __m128d dudx = _mm_set_pd(pair[1].dudx, pair[0].dudx);
    const __m128d dvdx = _mm_set_pd(pair[1].dvdx, pair[0].dvdx);
    const __m128d dudy = _mm_set_pd(pair[1].dudy, pair[0].dudy);
    const __m128d dvdy = _mm_set_pd(pair[1].dvdy, pair[0].dvdy);
    double xx[2]{};
    double yy[2]{};
    double xy[2]{};
    _mm_storeu_pd(xx, _mm_add_pd(_mm_mul_pd(dudx, dudx),
                                 _mm_mul_pd(dvdx, dvdx)));
    _mm_storeu_pd(yy, _mm_add_pd(_mm_mul_pd(dudy, dudy),
                                 _mm_mul_pd(dvdy, dvdy)));
    _mm_storeu_pd(xy, _mm_add_pd(_mm_mul_pd(dudx, dudy),
                                 _mm_mul_pd(dvdx, dvdy)));
    for (size_t lane = 0; lane < 2; ++lane) {
        const double majorSquared = 0.5 * (
            xx[lane] + yy[lane] +
            std::hypot(xx[lane] - yy[lane], 2.0 * xy[lane]));
        const double rho = std::sqrt(std::max(0.0, majorSquared));
        if (!std::isfinite(rho)) {
            result[lane] = {};
            continue;
        }
        const double lod = std::clamp(
            std::log2(std::max(rho, 1.0)), 0.0,
            static_cast<double>(maxLevel));
        uint32_t lowerLevel = static_cast<uint32_t>(std::floor(lod));
        uint32_t weightQ12 = static_cast<uint32_t>(std::lround(
            (lod - lowerLevel) * kLodWeightScale));
        if (weightQ12 == kLodWeightScale && lowerLevel < maxLevel) {
            ++lowerLevel;
            weightQ12 = 0;
        }
        result[lane] = {
            lowerLevel,
            weightQ12 == 0 ? lowerLevel : std::min(lowerLevel + 1, maxLevel),
            weightQ12,
            true};
    }
}

void analyzeTextureFootprintPair(const PerspectiveUv pair[2],
                                 TextureFootprint result[2]) {
    const __m128d dudx = _mm_set_pd(pair[1].dudx, pair[0].dudx);
    const __m128d dvdx = _mm_set_pd(pair[1].dvdx, pair[0].dvdx);
    const __m128d dudy = _mm_set_pd(pair[1].dudy, pair[0].dudy);
    const __m128d dvdy = _mm_set_pd(pair[1].dvdy, pair[0].dvdy);
    double uu[2]{};
    double vv[2]{};
    double uv[2]{};
    double determinant[2]{};
    _mm_storeu_pd(uu, _mm_add_pd(_mm_mul_pd(dudx, dudx),
                                 _mm_mul_pd(dudy, dudy)));
    _mm_storeu_pd(vv, _mm_add_pd(_mm_mul_pd(dvdx, dvdx),
                                 _mm_mul_pd(dvdy, dvdy)));
    _mm_storeu_pd(uv, _mm_add_pd(_mm_mul_pd(dudx, dvdx),
                                 _mm_mul_pd(dudy, dvdy)));
    _mm_storeu_pd(determinant, _mm_sub_pd(_mm_mul_pd(dudx, dvdy),
                                          _mm_mul_pd(dudy, dvdx)));
    for (size_t lane = 0; lane < 2; ++lane) {
        const double majorSquared = 0.5 * (
            uu[lane] + vv[lane] +
            std::hypot(uu[lane] - vv[lane], 2.0 * uv[lane]));
        if (!std::isfinite(majorSquared) || majorSquared < 0.0) {
            result[lane] = {};
            continue;
        }
        TextureFootprint value{};
        value.major = std::sqrt(majorSquared);
        if (value.major > 0.0)
            value.minor = std::abs(determinant[lane]) / value.major;
        const double eigenvectorU = majorSquared - vv[lane];
        const double eigenvectorV = uv[lane];
        const double eigenvectorLength =
            std::hypot(eigenvectorU, eigenvectorV);
        if (eigenvectorLength > std::numeric_limits<double>::epsilon() &&
            std::isfinite(eigenvectorLength)) {
            value.majorU = eigenvectorU / eigenvectorLength;
            value.majorV = eigenvectorV / eigenvectorLength;
        } else if (uu[lane] < vv[lane]) {
            value.majorU = 0.0;
            value.majorV = 1.0;
        }
        if (value.majorU < 0.0 ||
            (value.majorU == 0.0 && value.majorV < 0.0)) {
            value.majorU = -value.majorU;
            value.majorV = -value.majorV;
        }
        value.valid = std::isfinite(value.major) &&
                      std::isfinite(value.minor) &&
                      std::isfinite(value.majorU) &&
                      std::isfinite(value.majorV);
        result[lane] = value;
    }
}

MipLodSelection selectMipLevelsFromLod(double lod, uint32_t maxLevel) {
    if (!std::isfinite(lod)) return {};
    lod = std::clamp(lod, 0.0, static_cast<double>(maxLevel));
    uint32_t lowerLevel = static_cast<uint32_t>(std::floor(lod));
    uint32_t weightQ12 = static_cast<uint32_t>(std::lround(
        (lod - lowerLevel) * kLodWeightScale));
    if (weightQ12 == kLodWeightScale && lowerLevel < maxLevel) {
        ++lowerLevel;
        weightQ12 = 0;
    }
    return {lowerLevel,
            weightQ12 == 0 ? lowerLevel : std::min(lowerLevel + 1, maxLevel),
            weightQ12,
            true};
}

double smoothUnitInterval(double value) {
    value = std::clamp(value, 0.0, 1.0);
    return value * value * (3.0 - 2.0 * value);
}

bool approximateNextPerspectiveUv(const PerspectiveUv& start, double qNext,
                                  double dqdx, double& u, double& v) {
    if (!(qNext > 0.0) || !std::isfinite(qNext)) return false;
    const double relativeQ = dqdx * start.inverseQ;
    const double absoluteRelativeQ = std::abs(relativeQ);
    if (!std::isfinite(relativeQ) || absoluteRelativeQ >= 1.0) return false;
    const double errorScale = (relativeQ * relativeQ) /
                              (1.0 - absoluteRelativeQ);
    const double errorBound = errorScale *
        std::max(std::abs(start.dudx), std::abs(start.dvdx));
    if (!std::isfinite(errorBound) ||
        errorBound > kErrorTolerance)
        return false;

    const double correctedStep = 1.0 - relativeQ;
    u = start.u + start.dudx * correctedStep;
    v = start.v + start.dvdx * correctedStep;
    return std::isfinite(u) && std::isfinite(v);
}

void resolvePerspectiveUvExact(double q, double uOverQ, double vOverQ,
                               bool scalarOracle, double& u, double& v) {
    if (scalarOracle) {
        u = uOverQ / q;
        v = vOverQ / q;
    } else {
        const double inverseQ = 1.0 / q;
        u = uOverQ * inverseQ;
        v = vOverQ * inverseQ;
    }
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
uint32_t verifyPerspectiveRecoveryMath() {
    uint32_t state = 0x7f4a7c15u;
    auto signedUnit = [&state]() {
        state = state * 1664525u + 1013904223u;
        return static_cast<double>(state >> 8) / 16777215.0 * 2.0 - 1.0;
    };
    uint32_t approximated = 0;
    for (uint32_t test = 0; test < 50000; ++test) {
        const double q = 1e-5 + (signedUnit() + 1.0) * 0.05;
        const double dqdx = q * signedUnit() * 0.2;
        const double dqdy = q * signedUnit() * 0.2;
        const double u = (signedUnit() + 1.0) * 128.0;
        const double v = (signedUnit() + 1.0) * 128.0;
        const double dudx = signedUnit() * 8.0;
        const double dvdx = signedUnit() * 8.0;
        const double dudy = signedUnit() * 8.0;
        const double dvdy = signedUnit() * 8.0;
        const double uOverQ = u * q;
        const double vOverQ = v * q;
        const double duOverQdx = dudx * q + u * dqdx;
        const double dvOverQdx = dvdx * q + v * dqdx;
        const double duOverQdy = dudy * q + u * dqdy;
        const double dvOverQdy = dvdy * q + v * dqdy;
        PerspectiveUv recovered{};
        if (!recoverPerspectiveUv(q, uOverQ, vOverQ, dqdx, dqdy,
                                 duOverQdx, duOverQdy,
                                 dvOverQdx, dvOverQdy, recovered))
            return 0;

        constexpr double step = 1e-5;
        const double finiteDifferenceU =
            ((uOverQ + step * duOverQdx) / (q + step * dqdx) -
             (uOverQ - step * duOverQdx) / (q - step * dqdx)) / (2.0 * step);
        const double finiteDifferenceV =
            ((vOverQ + step * dvOverQdx) / (q + step * dqdx) -
             (vOverQ - step * dvOverQdx) / (q - step * dqdx)) / (2.0 * step);
        const double finiteDifferenceUy =
            ((uOverQ + step * duOverQdy) / (q + step * dqdy) -
             (uOverQ - step * duOverQdy) / (q - step * dqdy)) / (2.0 * step);
        const double finiteDifferenceVy =
            ((vOverQ + step * dvOverQdy) / (q + step * dqdy) -
             (vOverQ - step * dvOverQdy) / (q - step * dqdy)) / (2.0 * step);
        const auto derivativeMatches = [](double actual, double expected) {
            return std::abs(actual - expected) <=
                   2e-5 * std::max(1.0, std::abs(expected));
        };
        if (!derivativeMatches(recovered.dudx, finiteDifferenceU) ||
            !derivativeMatches(recovered.dvdx, finiteDifferenceV) ||
            !derivativeMatches(recovered.dudy, finiteDifferenceUy) ||
            !derivativeMatches(recovered.dvdy, finiteDifferenceVy))
            return 0;

        const double qNext = q + dqdx;
        double approximateU = 0.0;
        double approximateV = 0.0;
        if (approximateNextPerspectiveUv(recovered, qNext, dqdx,
                                         approximateU, approximateV)) {
            const double exactU = (uOverQ + duOverQdx) / qNext;
            const double exactV = (vOverQ + dvOverQdx) / qNext;
            if (std::abs(approximateU - exactU) >
                    kErrorTolerance + 1e-10 ||
                std::abs(approximateV - exactV) >
                    kErrorTolerance + 1e-10)
                return 0;
            ++approximated;
        }
    }
    return approximated > 1000 ? 1u : 0u;
}
#endif

}  // namespace perspective
}  // namespace enhanced
}  // namespace voodka
