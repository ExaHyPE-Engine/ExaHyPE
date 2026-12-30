# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
import os

from .dynamic_rupture_scenario import DynamicRuptureScenario


class Husavik(DynamicRuptureScenario):
    """Simulates an earthquake in the north Iceland region, around the Húsavı́k-Flatey fault
    (section 8.5 of https://mediatum.ub.tum.de/node?id=1639212).
    """

    domain_offset = [-48.1, 0.0, -48.2]
    domain_size = [96.4, 96.4, 96.4]

    end_time = 25.0

    # Reuses the tracer positions of a setup with 241 cells per axis by Leonhard Rannabauer, so they can be slightly
    # off on other grids.
    tracer_coordinates = [
        [9.376232362467874, 0.0001, 33.85099388956314],  # body6.75st33.85dp0.09
        [8.246753305766788, 0.0001, 11.638967936983136],  # body5.48st11.64dp0.03
        [0.7195568229321125, 0.0001, 17.21881025466928],  # body-1.53st17.22dp-0.00
        [6.327888926556476, 0.0001, 25.284520456084465],  # body3.82st25.28dp0.07
        [0.6536504638487628, 0.0001, 8.417249776348854],  # body-1.13st8.42dp-0.19
        [14.164660762183253, 0.0001, 15.356787444428392],  # body10.95st15.36dp0.10
        [1.3017916972263137, 0.0001, 15.034320297763315],  # body-1.05st15.03dp-0.00
        [25.435497238874177, 0.0001, 15.401601578655573],  # body22.92st15.40dp0.16
        [17.176126224582518, 0.0001, 7.010609949850732],  # body15.19st7.01dp-0.07
        [-4.492292804805409, 0.0001, 2.131659303817287],  # body-4.98st2.13dp-0.64
        [0.6555189792723084, 0.0001, -12.686892531023204],  # body1.98st-12.69dp-0.04
        [26.253429292802664, 0.0001, -6.9879120653472455],  # body27.40st-6.99dp0.04
        [24.94953750613164, 0.0001, -20.029540641285166],  # body27.62st-20.03dp-0.74
        [0.8540967046388133, 0.0001, -13.184495969619547],  # body2.34st-13.18dp-0.06
        [5.621345523615631, 0.0001, -9.743473279568661],  # body6.72st-9.74dp-0.05
        [-1.6476579634324366, 0.0001, -19.484646795241588],  # body0.57st-19.48dp0.06
        [17.766222982618473, 0.0001, -28.1068295777377],  # body21.14st-28.11dp-0.91
        [25.39664055692495, 0.0001, -33.966402224667945],  # body28.13st-33.97dp-0.37
        [28.08399500705491, 0.0001, -24.61055416454974],  # body30.73st-24.61dp-0.55
        [36.51336697284584, 0.0001, -42.29182654225224],  # body38.37st-42.29dp-0.13
        [
            9.376232362467874,
            -0.08808115836556851,
            33.85099388956314,
        ],  # body6.75st33.85dp0.00
        [
            8.246753305766788,
            -0.027295721133612005,
            11.638967936983136,
        ],  # body5.48st11.64dp0.00
        [
            0.7195568229321125,
            0.0011934993109008474,
            17.21881025466928,
        ],  # body-1.53st17.22dp0.00
        [
            6.327888926556476,
            -0.06958613567893224,
            25.284520456084465,
        ],  # body3.82st25.28dp0.00
        [
            0.6536504638487628,
            0.18714757066801724,
            8.417249776348854,
        ],  # body-1.13st8.42dp0.00
        [
            14.164660762183253,
            -0.09536041761818126,
            15.356787444428392,
        ],  # body10.95st15.36dp0.00
        [
            1.3017916972263137,
            0.0029445021370122504,
            15.034320297763315,
        ],  # body-1.05st15.03dp0.00
        [
            25.435497238874177,
            -0.1627025699401088,
            15.401601578655573,
        ],  # body22.92st15.40dp0.00
        [
            17.176126224582518,
            0.0665791035924741,
            7.010609949850732,
        ],  # body15.19st7.01dp0.00
        [
            -4.492292804805409,
            0.6364933043727774,
            2.131659303817287,
        ],  # body-4.98st2.13dp0.00
        [
            0.6555189792723084,
            0.0353022881074736,
            -12.686892531023204,
        ],  # body1.98st-12.69dp0.00
        [
            26.253429292802664,
            -0.03509966432142164,
            -6.9879120653472455,
        ],  # body27.40st-6.99dp0.00
        [
            24.94953750613164,
            0.7298889865128331,
            -20.029540641285166,
        ],  # body27.62st-20.03dp0.00
        [
            0.8540967046388133,
            0.05651829134625075,
            -13.184495969619547,
        ],  # body2.34st-13.18dp0.00
        [
            5.621345523615631,
            0.0534422072164773,
            -9.743473279568661,
        ],  # body6.72st-9.74dp0.00
        [
            -1.6476579634324366,
            -0.06441300382012116,
            -19.484646795241588,
        ],  # body0.57st-19.48dp0.00
        [
            17.766222982618473,
            0.8969251457533431,
            -28.1068295777377,
        ],  # body21.14st-28.11dp0.00
        [
            25.39664055692495,
            0.3685598288835763,
            -33.966402224667945,
        ],  # body28.13st-33.97dp0.00
        [
            28.08399500705491,
            0.5510383744940981,
            -24.61055416454974,
        ],  # body30.73st-24.61dp0.00
        [
            36.51336697284584,
            0.12614619980480768,
            -42.29182654225224,
        ],  # body38.37st-42.29dp0.00
    ]

    fault_coordinates = []

    def domain_perturbations(self):
        return """
  faultNormal   = 0;
  faultPosition = _curvi->split(
    faultNormal,
    14.7,
    [](const tarch::la::Vector<DIMENSIONS, double> x) {
      static const tarch::reader::NetCDFFieldSampler<2> netcdfSampler(
        {
          {"perturbation", "husavik-fault.nc"}
        },
        {112.823, 111.706},
        {-56.406, -1.106}
      );
      // Moves the plane x = 14.7 onto the fault surface of the file.
      return netcdfSampler.samplePiecewiseConstant(
        "perturbation",
        {x[2], x[1]}
      );
    }
  );

  _curvi->applyPerturbation(
    1,
    [](const tarch::la::Vector<DIMENSIONS, double> x) {
      static const tarch::reader::NetCDFFieldSampler<2> netcdfSampler(
        {
          {"perturbation", "husavik-topography.nc"}
        },
        {DomainSize[0], DomainSize[2]},
        {DomainOffset[0], DomainOffset[2]}
      );
      return netcdfSampler.samplePiecewiseConstant(
        "perturbation",
        {x[0], x[2]}
      );
    }
  );
"""

    def initial_conditions(self):
        return """
        // Reads the material from a NetCDF file down to a depth of about 14.875 km and interpolates it linearly between
        // tabulated values below that depth.
        static const tarch::reader::NetCDFFieldSampler<3> materialSampler(
          {
            {"rho", "husavik-material.nc", "rho", {"x", "y", "z"}},
            {"cp",  "husavik-material.nc", "cp",  {"x", "y", "z"}},
            {"cs",  "husavik-material.nc", "cs",  {"x", "y", "z"}}
          },
          {
            (746984.1-563984.1),
            (7472491-7234491),
            (14875+1625.)
          },
          {
            563984.1,
            7234491,
            -1625.
          }
        );

        // Rotates the position into the map coordinates of the file.
        const double xx = 634870.90025815+(500*x[0]-866.02540378*x[2]);
        const double y  = 7327057.0394108+(866.02540378*x[0]+500*x[2]);
        const double z  = 1000.*x[1];

        Q[Shortcuts::rho] = materialSampler.samplePiecewiseConstant(
          "rho", {xx, y, z}
        );
        Q[Shortcuts::cp] = materialSampler.samplePiecewiseConstant(
          "cp", {xx, y, z}
        );
        Q[Shortcuts::cs] = materialSampler.samplePiecewiseConstant(
          "cs", {xx, y, z}
        );

        if (Q[Shortcuts::rho] > 0.0) {
          // Skips the interpolation, because the file covers every point with a positive density.
          return;
        }

        static constexpr double Depth[11] = {
          -3.0, 0.5, 2.5, 5.0, 7.0, 11.,
          20., 28., 32., 60., 200.
        };
        static constexpr double Density[11] = {
          2.5, 2.5, 2.7, 2.8, 2.85, 2.95,
          2.95, 3.1, 3.15, 3.26, 3.33
        };
        static constexpr double PressureWaveSpeed[11] = {
          3.8, 3.8, 5.2, 6.5, 6.8, 7.0,
          7.09, 7.25, 7.4, 7.7, 8.0
        };
        static constexpr double ShearWaveSpeed[11] = {
          2.159073875530895,  2.159073875530895,
          2.95453198650129,   3.6931887112822785,
          3.8636406792357922, 3.9772659035820834,
          4.028416015411062,  4.119309368986427,
          4.204532701513361,  4.374984662549803,
          4.45
        };

        int i = 1;
        while (x[1] > Depth[i]) {
          i++;
        }

        const double weight = (x[1] - Depth[i - 1]) / (Depth[i] - Depth[i - 1]);
        Q[Shortcuts::rho] = Density[i - 1] + weight * (Density[i] - Density[i - 1]);
        Q[Shortcuts::cp]  = PressureWaveSpeed[i - 1] + weight * (PressureWaveSpeed[i] - PressureWaveSpeed[i - 1]);
        Q[Shortcuts::cs]  = ShearWaveSpeed[i - 1] + weight * (ShearWaveSpeed[i] - ShearWaveSpeed[i - 1]);
"""

    def generate_required_files(self):
        super().generate_required_files()

        for file in [
            # Takes the material from https://zenodo.org/records/7990543, because the original setup
            # (https://zenodo.org/records/6386282) lacks it.
            "husavik-material.nc",
            "husavik-fault.nc",
            "husavik-topography.nc",
        ]:
            self.copy_file_to_current_folder(
                f"{os.path.dirname(os.path.realpath(__file__))}/specs/husavik/{file}",
                file,
            )

    # TODO: Translate the data from the YAML files to here, and ascertain what directions any of it is in.
    dynamic_rupture_parameters = {
        "initialStresses": """
    constexpr double StaticFriction  = 0.55;
    constexpr double DynamicFriction = 0.1;
    constexpr double Cohesion        = 0.0;
    // Sets the direction of the maximum horizontal stress to the strike of the fault plus 30 degrees.
    constexpr double MaxStressDirection = 140.0 * std::numbers::pi / 180.0;
    // Induces transpression for a stress ratio below 0.5 and transtension otherwise.
    constexpr double StressRatio = 0.5;
    // Sets the relative prestress ratio R, which relates to the seismic ratio S by S = 1/R - 1.
    constexpr double RelativePrestress = 0.55;

    const double z               = -1000.0 * x[1];
    const double confiningStress = 2670.0 * 0.4 * 9.8 * std::fmin(-1500.0, z);

    // Follows equation A4 of Aochi and Madariaga (2003) for the most favourable direction.
    constexpr double Alpha         = (2.0 * StressRatio - 1.0) / 3.0;
    const double     faultAngle    = std::numbers::pi / 4.0 - 0.5 * std::atan(StaticFriction);
    const double     sineOfAngle   = std::sin(2.0 * faultAngle);
    const double     shiftedCosine = Alpha + std::cos(2.0 * faultAngle);
    // Assumes that the vertical stress equals the effective confining stress, because the scaling below restores the
    // vertical stress if this is wrong.
    const double effectiveConfiningStress = std::fabs(confiningStress);
    const double stressRadius =
      (DynamicFriction * effectiveConfiningStress
       + RelativePrestress * (Cohesion + (StaticFriction - DynamicFriction) * effectiveConfiningStress))
      / (sineOfAngle + DynamicFriction * shiftedCosine
         + RelativePrestress * (StaticFriction - DynamicFriction) * shiftedCosine);
    const double meanStress          = effectiveConfiningStress - Alpha * stressRadius;
    const double maxHorizontalStress = meanStress + stressRadius;
    const double minHorizontalStress = meanStress - stressRadius;
    const double verticalStress      = meanStress - stressRadius + 2.0 * stressRadius * StressRatio;

    double taper = 0.001;
    if (z >= -9000.0) {
      taper = 1.0;
    } else if (z >= -11000.0) {
      const double depthFraction = 1.0 - (z + 11000.0) / 2000.0;
      taper = 1.0 - (3.0 * depthFraction * depthFraction - 2.0 * depthFraction * depthFraction * depthFraction);
    }

    // Negates the stresses, because a compressive stress is negative in the convention of SeisSol.
    const double cosine   = std::cos(MaxStressDirection);
    const double sine     = std::sin(MaxStressDirection);
    const double stressXX = -(cosine * cosine * minHorizontalStress + sine * sine * maxHorizontalStress)
                          * effectiveConfiningStress / verticalStress;
    const double stressYY = -(sine * sine * minHorizontalStress + cosine * cosine * maxHorizontalStress)
                          * effectiveConfiningStress / verticalStress;
    const double stressXY = -cosine * sine * (maxHorizontalStress - minHorizontalStress)
                          * effectiveConfiningStress / verticalStress;

    const double taperedXX = taper * stressXX + (1.0 - taper) * confiningStress;
    const double taperedYY = taper * stressYY + (1.0 - taper) * confiningStress;
    const double taperedXY = taper * stressXY;

    sxx = 0.000001 * (0.25 * taperedXX + 0.8660254 * taperedXY + 0.75 * taperedYY);
    syy = 0.000001 * (taper * -effectiveConfiningStress + (1.0 - taper) * confiningStress);
    szz = 0.000001 * (0.75 * taperedXX - 0.8660254 * taperedXY + 0.25 * taperedYY);
    sxy = 0;
    sxz = 0.000001 * (-0.4330127 * taperedXX - 0.5 * taperedXY + 0.4330127 * taperedYY);
    syz = 0;
    """,
        "n_yz": "return 0;",
        "cohesion": """
  constexpr double CohesionDepth = 10.0;
  return 0.4 + 2.0 * std::fmax(CohesionDepth - x[1], 0.0) / CohesionDepth;
""",
        "forced_rupture_time": """
  constexpr double CriticalRadius = 3000.0;
  constexpr double RuptureSpeed   = 0.7 * 3800.0;
  const double     xx             = 634870.90025815 + (500 * x[0] - 866.02540378 * x[2]);
  const double     y              = 7327057.0394108 + (866.02540378 * x[0] + 500 * x[2]);
  const double     z              = -1000.0 * x[1];
  const double     radius         = std::sqrt(
    std::pow(xx - 639613.9, 2.0) + std::pow(y - 7340258.5, 2.0) + std::pow(z + 5000.0, 2.0)
  );
  if (radius <= CriticalRadius) {
    return radius / RuptureSpeed
         + 0.081 * CriticalRadius / RuptureSpeed * (1.0 / (1.0 - std::pow(radius / CriticalRadius, 2.0)) - 1.0);
  }
  return 1000000000.0;
""",
        "d_c": "return 0.5;",
        "mu_d": 0.1,
        "mu_s": 0.55,
        "t0_rupture": 0.5,
        "f_cy": 0,
        "f_wy": 13.5,
        "f_cz": 0.1619223838720245,
        "f_wz": 42.20463397793492,
    }
