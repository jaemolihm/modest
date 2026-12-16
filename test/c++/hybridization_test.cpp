#include "./common.hpp"
#include <chrono>

using namespace triqs;

// Fixture: two M x M blocks on an n_iw fermionic mesh, with
//   G(iw)         = (iw - eps - 0.3 i - A / iw - S0)^{-1},
//   Sigma_dyn(iw) = A / iw,  Sigma_static = S0,
// eps, A, S0 Hermitian and distinct per block.
struct hybridization_fixture {
  std::vector<nda::matrix<dcomplex>> eps, Sigma_static;
  block_gf<mesh::imfreq, matrix_valued> G, Sigma_dynamic;

  hybridization_fixture(long n_iw, long M) {
    auto mesh      = mesh::imfreq{12.894, mesh::Fermion, n_iw};
    auto gf_struct = gf_struct_t{{"up", M}, {"down", M}};
    G              = block_gf{mesh, gf_struct};
    Sigma_dynamic  = block_gf{mesh, gf_struct};
    for (auto bl : range(2)) {
      auto e = nda::matrix<dcomplex>(M, M), a = nda::matrix<dcomplex>(M, M), s = nda::matrix<dcomplex>(M, M);
      for (auto [i, j] : e.indices()) {
        e(i, j) = (i == j) ? -1.0 + 2.0 * i / (M - 1) + 0.1 * bl : dcomplex{0.05 * (i + j), 0.02 * (int(i) - int(j))};
        a(i, j) = (i == j) ? 0.5 + 0.1 * i : dcomplex{0.03, 0.01 * (int(i) - int(j))};
        s(i, j) = (i == j) ? 0.2 * i - 0.3 * bl : dcomplex{0.04, -0.02 * (int(i) - int(j))};
      }
      eps.push_back(e);
      Sigma_static.push_back(s);
      for (auto &&[n, w] : enumerate(mesh)) {
        auto iw                                = dcomplex(w);
        Sigma_dynamic[bl].data()(n, r_all, r_all) = a / iw;
        auto Ginv                              = nda::matrix<dcomplex>(iw * nda::eye<dcomplex>(M) - e - s - a / iw);
        Ginv(r_all, r_all) -= dcomplex{0, 0.3} * nda::eye<dcomplex>(M);
        G[bl].data()(n, r_all, r_all) = nda::linalg::inv(Ginv);
      }
    }
  }
};

// Reference: Delta(iw_n) = iw_n - eps - G(iw_n)^{-1} - Sigma_dyn(iw_n) - Sigma_static, one matrix inverse per point.
auto hybridization_reference(hybridization_fixture const &f, bool with_sigma) {
  auto Delta = f.G;
  for (auto bl : range(2)) {
    auto M = f.eps[bl].extent(0);
    for (auto &&[n, w] : enumerate(f.G[bl].mesh())) {
      auto d = nda::matrix<dcomplex>(dcomplex(w) * nda::eye<dcomplex>(M) - f.eps[bl]
                                     - nda::linalg::inv(nda::matrix<dcomplex>(f.G[bl].data()(n, r_all, r_all))));
      if (with_sigma) d -= nda::matrix<dcomplex>(f.Sigma_dynamic[bl].data()(n, r_all, r_all)) + f.Sigma_static[bl];
      Delta[bl].data()(n, r_all, r_all) = d;
    }
  }
  return Delta;
}

TEST(Hybridization, MatchesPointwiseReference) {
  auto f = hybridization_fixture{64, 4};
  for (bool with_sigma : {false, true}) {
    auto Delta     = with_sigma ? hybridization(f.eps, f.G, f.Sigma_dynamic, f.Sigma_static) : hybridization(f.eps, f.G);
    auto Delta_ref = hybridization_reference(f, with_sigma);
    for (auto bl : range(2)) EXPECT_ARRAY_NEAR(Delta[bl].data(), Delta_ref[bl].data(), 1e-12);
  }
  // With Sigma, Delta = 0.3 i (analytic, from the fixture).
  auto Delta = hybridization(f.eps, f.G, f.Sigma_dynamic, f.Sigma_static);
  for (auto bl : range(2))
    for (auto n : range(Delta[bl].mesh().size()))
      EXPECT_ARRAY_NEAR(Delta[bl].data()(n, r_all, r_all), nda::matrix<dcomplex>(dcomplex{0, 0.3} * nda::eye<dcomplex>(4)), 1e-12);
}

// G^{-1} is computed once per block, not once per frequency: O(n_iw M^3) per block.
// n_iw = 1025, M = 5 (both overloads) takes ~8 s when G is inverted at every point and ~10 ms otherwise.
TEST(Hybridization, Timing) {
  auto f  = hybridization_fixture{1025, 5};
  auto t0 = std::chrono::steady_clock::now();
  auto D1 = hybridization(f.eps, f.G);
  auto D2 = hybridization(f.eps, f.G, f.Sigma_dynamic, f.Sigma_static);
  auto dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::cout << "hybridization, n_iw 1025, M 5, both overloads: " << dt << " s\n";
  EXPECT_LT(dt, 0.5);
}
