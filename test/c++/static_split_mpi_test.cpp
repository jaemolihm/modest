// k-chunk MPI paths of charge_density_correction, density and forces (each rank sums its chunk of the 35 k-points,
// uneven on 2 ranks): the results on every rank equal the dense references, which loop over all k on each rank.
#include "./charge_update_case.hpp"

// Dense N_k = U f(β(e − μ)) U† + (1/β) Σ_n [G_k − U (iω_n + μ − e)⁻¹ U†] at one (k, σ), G_k by inversion.
nda::matrix<dcomplex> dense_band_density(charge_update_case const &c, double mu, long k, long sigma) {
  auto const &mesh = c.Sigma_dynamic(0, 0).mesh();
  double beta      = mesh.beta();
  auto decomp      = get_struct(c.Sigma_dynamic).dims(r_all, 0) | tl::to<std::vector>();
  long n           = c.obe.H.N_nu(sigma, k);
  auto Hinf        = nda::matrix<dcomplex>{c.obe.H.H(sigma, k) + dense_upfold(c.obe, decomp, k, sigma, [&](long a) { return c.Sigma_static(a, sigma); })};
  auto [e, U]      = nda::linalg::eigh(Hinf);
  auto Uf          = nda::matrix<dcomplex>{U};
  for (long j = 0; j < n; ++j) Uf(r_all, j) *= fermi_function(beta, e(j) - mu);
  auto N = nda::matrix<dcomplex>{Uf * dagger(U)};
  for (auto &&[i_w, iw] : enumerate(mesh)) {
    auto z     = dcomplex(iw) + mu;
    auto U_dyn = dense_upfold(c.obe, decomp, k, sigma, [&](long a) { return nda::matrix<dcomplex>{c.Sigma_dynamic(a, sigma).data()(i_w, r_all, r_all)}; });
    N += (nda::linalg::inv(nda::matrix<dcomplex>{z * nda::eye<dcomplex>(n) - Hinf - U_dyn})
          - nda::linalg::inv(nda::matrix<dcomplex>{z * nda::eye<dcomplex>(n) - Hinf}))
       / beta;
  }
  return N;
}

void check_against_dense(bool with_static, bool with_dynamic) {
  auto c = make_charge_update_case(with_static, with_dynamic, 128);
  add_projector_derivatives(c.obe, 2);
  double mu = -0.04445945328245646;
  auto ref  = dense_reference(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  EXPECT_NEAR(density(c.obe, mu, c.Sigma_dynamic, c.Sigma_static), ref.density, 1e-11);
  auto F = forces(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  for (long d = 0; d < 2; ++d) EXPECT_NEAR(F(d), ref.forces(d), 1e-11) << "delta " << d;
  auto N     = charge_density_correction(c.obe, mu, c.Sigma_dynamic, c.Sigma_static);
  double err = 0;
  for (auto k : range(c.obe.H.n_k()))
    for (auto sigma : range(N.extent(1))) {
      auto R = nda::range(c.obe.H.N_nu(sigma, k));
      err    = std::max(err, max_element(abs(dense_band_density(c, mu, k, sigma) - N(k, sigma, R, R))));
    }
  EXPECT_LT(err, 1e-11);
}

TEST(static_split_mpi, zero_sigma) { check_against_dense(false, false); }    // NOLINT
TEST(static_split_mpi, static_sigma) { check_against_dense(true, false); }   // NOLINT
TEST(static_split_mpi, dynamic_sigma) { check_against_dense(true, true); }   // NOLINT

MPI_TEST_MAIN
