# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
from .equation import Equation


class SWE(Equation):
    def __init__(self, dimensions=2):
        if dimensions != 2:
            raise ValueError(
                "Terminated because the shallow water equations run in 2D and the "
                f"scenario asks for {dimensions}D. Build the scenario in 2D"
            )
        self.dimensions = 2
        self.unknowns = {"h": 1, "hv": 2, "b": 1}
        self.auxiliary_variables = 0

    def eigenvalues(self):
        return """
    constexpr auto Gravity = 9.81;

    const auto u = Q[Shortcuts::hv + normal] / Q[Shortcuts::h];
    const auto c = std::sqrt(Gravity * Q[Shortcuts::h]);

    return std::fmax(std::abs(u + c), std::abs(u - c));
"""

    def flux(self):
        return """
    const auto inverseHeight = 1 / Q[Shortcuts::h];

    F[Shortcuts::h] = Q[Shortcuts::hv + normal];
    F[Shortcuts::hv+0] = Q[Shortcuts::hv + normal] * Q[Shortcuts::hv+0] * inverseHeight;
    F[Shortcuts::hv+1] = Q[Shortcuts::hv + normal] * Q[Shortcuts::hv+1] * inverseHeight;
    F[Shortcuts::b] = 0;
"""

    def ncp(self):
        return """
    constexpr auto Gravity = 9.81;
    BTimesDeltaQ[Shortcuts::h] = 0;
    BTimesDeltaQ[Shortcuts::hv + normal] = Gravity * Q[Shortcuts::h] * (deltaQ[Shortcuts::h] + deltaQ[Shortcuts::b]);
    BTimesDeltaQ[Shortcuts::hv + 1 - normal] = 0;
    BTimesDeltaQ[Shortcuts::b] = 0;
"""

    def riemann_solver(self):
        return """
  double maxWaveSpeed = 0;
  constexpr auto Gravity = 9.81;
  for (int node = 0; node < DGOrder + 1; node++) {
    maxWaveSpeed = std::max(maxWaveSpeed, maxEigenvalue(QL + static_cast<std::ptrdiff_t>(node) * 4, x, h, t, dt, normal, parameters));
    maxWaveSpeed = std::max(maxWaveSpeed, maxEigenvalue(QR + static_cast<std::ptrdiff_t>(node) * 4, x, h, t, dt, normal, parameters));
  }

  for (int node = 0; node < DGOrder + 1; node++) {
    FL[node*4+Shortcuts::h] = 0.5*(
        FL[node*4+Shortcuts::h]+FR[node*4+Shortcuts::h]
      + maxWaveSpeed*((QL[node*4+Shortcuts::h]+QL[node*4+Shortcuts::b])-(QR[node*4+Shortcuts::h]+QR[node*4+Shortcuts::b]))
    );
    FL[node*4+Shortcuts::hv+0] = 0.5*(
        FL[node*4+Shortcuts::hv+0]+FR[node*4+Shortcuts::hv+0]
      + maxWaveSpeed*(QL[node*4+Shortcuts::hv+0]-QR[node*4+Shortcuts::hv+0])
    );
    FL[node*4+Shortcuts::hv+1] = 0.5*(
        FL[node*4+Shortcuts::hv+1]+FR[node*4+Shortcuts::hv+1]
      + maxWaveSpeed*(QL[node*4+Shortcuts::hv+1]-QR[node*4+Shortcuts::hv+1])
    );
    FL[node*4+Shortcuts::b] = 0;

    FR[node*4+Shortcuts::h]   = FL[node*4+Shortcuts::h];
    FR[node*4+Shortcuts::hv+0] = FL[node*4+Shortcuts::hv+0];
    FR[node*4+Shortcuts::hv+1] = FL[node*4+Shortcuts::hv+1];
    FR[node*4+Shortcuts::b]   = 0;

    const auto ncp = 0.5*Gravity*0.5
      *(QL[node*4+Shortcuts::h]+QR[node*4+Shortcuts::h])
      *((QR[node*4+Shortcuts::b]+QR[node*4+Shortcuts::h])-(QL[node*4+Shortcuts::b]+QL[node*4+Shortcuts::h]));
    FL[node*4+Shortcuts::hv+normal] += ncp;
    FR[node*4+Shortcuts::hv+normal] -= ncp;
  }
  return maxWaveSpeed;
"""
