
// C.f. https://numpy.org/doc/1.21/reference/c-api/array.html#importing-the-api
#define PY_ARRAY_UNIQUE_SYMBOL _cpp2py_ARRAY_API
#ifndef CLAIR_C2PY_WRAP_GEN
#ifdef __clang__
// #pragma clang diagnostic ignored "-W#warnings"
#endif
#ifdef __GNUC__
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wcast-function-type"
#pragma GCC diagnostic ignored "-Wcpp"
#endif

#define C2PY_VERSION_MAJOR 1
#define C2PY_VERSION_MINOR 0

#include <c2py/c2py.hpp>
#include <c2py/version_check.hpp>

using c2py::operator""_a;

// ==================== enums =====================

// ==================== module classes =====================

// ==================== module functions ====================

// density
static auto const _c2py_fun_72b9059b = c2py::dispatcher_f_kw_t{
   c2py::cfun(
      [](const triqs::modest::one_body_elements_tb &obe, double mu,
         const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static,
         const triqs::experimental::lattice::bz_int_options &opt) {
        return triqs::modest::density<triqs::mesh::imfreq>(obe, mu, Sigma_dynamic, Sigma_static, opt);
      },
      "obe", "mu", "Sigma_dynamic", "Sigma_static", "opt"),
   c2py::cfun([](const triqs::modest::one_body_elements_tb &obe, double mu, const triqs::mesh::imfreq &mesh,
                 const triqs::experimental::lattice::bz_int_options &opt) { return triqs::modest::density<triqs::mesh::imfreq>(obe, mu, mesh, opt); },
              "obe", "mu", "mesh", "opt"),
   c2py::cfun(
      [](const triqs::modest::one_body_elements_on_grid &obe, double mu,
         const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static) {
        return triqs::modest::density<triqs::mesh::imfreq>(obe, mu, Sigma_dynamic, Sigma_static);
      },
      "obe", "mu", "Sigma_dynamic", "Sigma_static"),
   c2py::cfun(
      [](const triqs::modest::one_body_elements_on_grid &obe, double mu,
         const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static) {
        return triqs::modest::density<triqs::mesh::dlr_imfreq>(obe, mu, Sigma_dynamic, Sigma_static);
      },
      "obe", "mu", "Sigma_dynamic", "Sigma_static")};

// density_nk
static auto const _c2py_fun_4d29b457 = c2py::dispatcher_f_kw_t{
   c2py::cfun([](const triqs::modest::one_body_elements_on_grid &obe, double mu, double beta) { return triqs::modest::density_nk(obe, mu, beta); },
              "obe", "mu", "beta")};

// find_chemical_potential
static auto const _c2py_fun_9f09ef1a =
   c2py::dispatcher_f_kw_t{
      c2py::cfun(
         [](const double target_density, const triqs::modest::one_body_elements_tb &obe,
            const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
            const nda::basic_array<
               nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
               nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static,
            const triqs::experimental::lattice::bz_int_options &opt, std::string method, double precision, bool verbosity) {
           return triqs::modest::find_chemical_potential<triqs::mesh::imfreq>(target_density, obe, Sigma_dynamic, Sigma_static, opt, method,
                                                                              precision, verbosity);
         },
         "target_density", "obe", "Sigma_dynamic", "Sigma_static", "opt", "method"_a = "dichotomy", "precision"_a = 1.e-5, "verbosity"_a = true),
      c2py::cfun(
         [](const double target_density, const triqs::modest::one_body_elements_tb &obe, const triqs::mesh::imfreq &mesh,
            const triqs::experimental::lattice::bz_int_options &opt, std::string method, double precision, bool verbosity) {
           return triqs::modest::find_chemical_potential<triqs::mesh::imfreq>(target_density, obe, mesh, opt, method, precision, verbosity);
         },
         "target_density", "obe", "mesh", "opt", "method"_a = "dichotomy", "precision"_a = 1.e-5, "verbosity"_a = true),
      c2py::cfun([](const double target_density, const triqs::modest::one_body_elements_on_grid &obe, double beta, std::string method,
                    double precision,
                    bool verbosity) { return triqs::modest::find_chemical_potential(target_density, obe, beta, method, precision, verbosity); },
                 "target_density", "obe", "beta", "method"_a = "dichotomy", "precision"_a = 1.e-5, "verbosity"_a = true),
      c2py::cfun(
         [](const double target_density, const triqs::modest::one_body_elements_on_grid &obe,
            const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
            const nda::basic_array<
               nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
               nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static,
            std::string method, double precision, bool verbosity) {
           return triqs::modest::find_chemical_potential<triqs::mesh::imfreq>(target_density, obe, Sigma_dynamic, Sigma_static, method, precision,
                                                                              verbosity);
         },
         "target_density", "obe", "Sigma_dynamic", "Sigma_static", "method"_a = "dichotomy", "precision"_a = 1.e-5, "verbosity"_a = true),
      c2py::cfun(
         [](const double target_density, const triqs::modest::one_body_elements_on_grid &obe,
            const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
            const nda::basic_array<
               nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
               nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static,
            std::string method, double precision, bool verbosity) {
           return triqs::modest::find_chemical_potential<triqs::mesh::dlr_imfreq>(target_density, obe, Sigma_dynamic, Sigma_static, method, precision,
                                                                                  verbosity);
         },
         "target_density", "obe", "Sigma_dynamic", "Sigma_static", "method"_a = "dichotomy", "precision"_a = 1.e-5, "verbosity"_a = true)};

// force_contribution_k_sigma
static auto const _c2py_fun_8d976065 = c2py::dispatcher_f_kw_t{
   c2py::cfun(
      [](const triqs::modest::one_body_elements_on_grid &obe, double mu, long k_idx, long sigma,
         const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static) {
        return triqs::modest::force_contribution_k_sigma<triqs::mesh::imfreq>(obe, mu, k_idx, sigma, Sigma_dynamic, Sigma_static);
      },
      "obe", "mu", "k_idx", "sigma", "Sigma_dynamic", "Sigma_static"),
   c2py::cfun(
      [](const triqs::modest::one_body_elements_on_grid &obe, double mu, long k_idx, long sigma,
         const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static) {
        return triqs::modest::force_contribution_k_sigma<triqs::mesh::dlr_imfreq>(obe, mu, k_idx, sigma, Sigma_dynamic, Sigma_static);
      },
      "obe", "mu", "k_idx", "sigma", "Sigma_dynamic", "Sigma_static")};

// forces
static auto const _c2py_fun_7ce29cd5 = c2py::dispatcher_f_kw_t{
   c2py::cfun(
      [](const triqs::modest::one_body_elements_on_grid &obe, double mu,
         const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static) {
        return triqs::modest::forces<triqs::mesh::imfreq>(obe, mu, Sigma_dynamic, Sigma_static);
      },
      "obe", "mu", "Sigma_dynamic", "Sigma_static"),
   c2py::cfun(
      [](const triqs::modest::one_body_elements_on_grid &obe, double mu,
         const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &Sigma_dynamic,
         const nda::basic_array<
            nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
            nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &Sigma_static) {
        return triqs::modest::forces<triqs::mesh::dlr_imfreq>(obe, mu, Sigma_dynamic, Sigma_static);
      },
      "obe", "mu", "Sigma_dynamic", "Sigma_static")};

static const auto _c2py_doc_72b9059b = _c2py_fun_72b9059b.doc(
   R"DOC(
[1] Compute the density of the lattice Green's function with a self-energy.

------

[2] Compute the density of the lattice Green's function without a self-energy.

------

[3, 4] Compute the density of the lattice Green's function with a self-energy.

With the static band Hamiltonian :math:`H^\infty_k = H_k + P_k^\dagger \Sigma_\mathrm{static} P_k`
(eigenvalues :math:`e_{kj}`) and :math:`G^\infty_k(i\omega_n) = (i\omega_n + \mu - H^\infty_k)^{-1}`,

.. math::

   n = \sum_{k\sigma} w_k \Big[ \sum_j f(\beta(e_{kj} - \mu))
   + \frac{1}{\beta} \sum_n \mathrm{tr}\big( G_k(i\omega_n) - G^\infty_k(i\omega_n) \big) \Big],

the trace of charge_density_correction. The Fermi part is exact for every band (a Matsubara sum of :math:`G_k` is
wrong for bands beyond the mesh cutoff); the remainder decays as :math:`1/\omega^3`, is summed without tail fit
(detail::matsubara_sum_of_remainder) and vanishes for :math:`\Sigma_\mathrm{dynamic} \equiv 0`, where it is skipped.
For a diagonal :math:`H_k`, :math:`\mathrm{tr}(G_k - G^0_k)` with :math:`G^0_k = (i\omega_n + \mu - \varepsilon_k)^{-1}`
is the rank-reduced Woodbury trace :math:`\mathrm{tr}(K\, Q M_0^{-2} Q^\dagger)` of Σ_total, and
:math:`\mathrm{tr}(G^0_k - G^\infty_k) = \sum_\nu (i\omega_n + \mu - \varepsilon_{k\nu})^{-1} - \sum_j (i\omega_n + \mu - e_{kj})^{-1}`.

------

Parameters
----------
obe : {par_0}
   One-body elements.
mu : {par_1}
   Chemical potential.
Sigma_dynamic : {par_2}
   Dynamic part of the embedded self-energy.
Sigma_static : {par_3}
   Static part of the embedded self-energy.
opt : {par_4}
   Container for options related to the integration of the BZ.
mesh : {par_5}
   Mesh on which local GF will be computed.

Returns
-------
{ret_0}
   Electron density of the lattice Green's function.
)DOC",
   {{c2py::python_typename<const triqs::modest::one_body_elements_tb &>(), c2py::python_typename<const triqs::modest::one_body_elements_on_grid &>()},
    {c2py::python_typename<double>()},
    {c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>(),
     c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>()},
    {c2py::python_typename<const nda::basic_array<
       nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
       nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &>()},
    {c2py::python_typename<const triqs::experimental::lattice::bz_int_options &>()},
    {c2py::python_typename<const triqs::mesh::imfreq &>()}},
   {c2py::python_typename<double>()});
static const auto _c2py_doc_4d29b457 = _c2py_fun_4d29b457.doc(R"DOC(
Compute number of particles :math:`n = \sum f(\beta(\varepsilon(k) - μ))`.
)DOC");
static const auto _c2py_doc_9f09ef1a = _c2py_fun_9f09ef1a.doc(
   R"DOC(
[1, 2, 4, 5] Find the chemical potenital from the local Green's function and self-energy given a target density.

------

[3] Find the chemical potenital from the local Green's function given a target density.

------

Parameters
----------
target_density : {par_0}
   Total electron density.
obe : {par_1}
   One-body elements.
Sigma_dynamic : {par_2}
   Dynamic part of the embedded self-energy.
Sigma_static : {par_3}
   Static part of the embedded self-energy.
opt : {par_4}
   Container for options related to integration of the BZ.
method : {par_5}
   Root finding method to use (default = `dichotomy`).
precision : {par_6}
   Precision to end search (default = 1e-5).
verbosity : {par_7}
   Printing of the root finder's progress (default = true).
mesh : {par_8}
   Mesh on which local GF will be computed.
beta : {par_9}
   Inverse temperature (units 1/eV).

Returns
-------
{ret_0}
   Chemical potential corresponding to target density.
)DOC",
   {{c2py::python_typename<const double>()},
    {c2py::python_typename<const triqs::modest::one_body_elements_tb &>(), c2py::python_typename<const triqs::modest::one_body_elements_on_grid &>()},
    {c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>(),
     c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>()},
    {c2py::python_typename<const nda::basic_array<
       nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
       nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &>()},
    {c2py::python_typename<const triqs::experimental::lattice::bz_int_options &>()},
    {c2py::python_typename<std::string>()},
    {c2py::python_typename<double>()},
    {c2py::python_typename<bool>()},
    {c2py::python_typename<const triqs::mesh::imfreq &>()},
    {c2py::python_typename<double>()}},
   {c2py::python_typename<double>()});
static const auto _c2py_doc_8d976065 = _c2py_fun_8d976065.doc(
   R"DOC(
Compute force contributions for a given k-point and spin (rank-reduced Woodbury).

Per ω, the force trace reduces to the active subspace exactly as in density():
:math:`\mathrm{tr}\big( K \cdot \delta G^0_{QQ}[\delta] \big)` with
:math:`K = \Sigma_a (I - G^0_{QQ}\,\Sigma_a)^{-1}` = detail::apply_K.

Parameters
----------
obe : {par_0}
   One-body elements.
mu : {par_1}
   Chemical potential.
k_idx : {par_2}
   K-point index.
sigma : {par_3}
   Spin index.
Sigma_dynamic : {par_4}
   Dynamic part of the embedded self-energy.
Sigma_static : {par_5}
   Static part of the embedded self-energy.

Returns
-------
[1] : {ret_0}
   Force contributions as a gf with target shape (n_delta,): data()(n, δ).

[2] : {ret_1}
   Force contributions as a gf with target shape (n_delta,): data()(n, δ).
)DOC",
   {{c2py::python_typename<const triqs::modest::one_body_elements_on_grid &>()},
    {c2py::python_typename<double>()},
    {c2py::python_typename<long>()},
    {c2py::python_typename<long>()},
    {c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>(),
     c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>()},
    {c2py::python_typename<const nda::basic_array<
       nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
       nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &>()}},
   {c2py::python_typename<triqs::gfs::gf<triqs::mesh::imfreq, triqs::gfs::tensor_valued<1>>>(),
    c2py::python_typename<triqs::gfs::gf<triqs::mesh::dlr_imfreq, triqs::gfs::tensor_valued<1>>>()});
static const auto _c2py_doc_7ce29cd5 = _c2py_fun_7ce29cd5.doc(
   R"DOC(
Compute force contributions from the lattice Green's function with a self-energy.

Computes the correction term to forces (no Kohn-Sham term included): for each projector derivative δ,
:math:`F_\delta = -\partial_\delta \Omega` at fixed ε, Σ and μ, with :math:`\Omega = -\frac{1}{\beta} \sum_n
\mathrm{Tr} \ln(-G^{-1})`, i.e. with :math:`V_\delta(i\omega) = \delta P_\delta^\dagger \Sigma(i\omega) P + P^\dagger \Sigma(i\omega) \delta P_\delta`,
:math:`\Sigma = \Sigma_\mathrm{dynamic} + \Sigma_\mathrm{static}`,

.. math::

   F_\delta = -\sum_{k\sigma} w_k \frac{1}{\beta} \sum_n \mathrm{tr}\big( G_k(i\omega_n) V_\delta(i\omega_n) \big).

The static part is exact: with :math:`H^\infty_k = \varepsilon_k + P_k^\dagger \Sigma_\mathrm{static} P_k = U \mathrm{diag}(e) U^\dagger`,
:math:`V^\infty_\delta = V_\delta|_{\Sigma_\mathrm{dynamic} = 0}` and :math:`v_{\delta j} = (U^\dagger V^\infty_\delta U)_{jj}`,

.. math::

   F_\delta = -\sum_{k\sigma} w_k \Big[ \sum_j f(\beta(e_j - \mu))\, v_{\delta j}
   + \frac{1}{\beta} \sum_n \Big( \mathrm{tr}(G_k V_\delta)(i\omega_n) - \sum_j \frac{v_{\delta j}}{i\omega_n + \mu - e_j} \Big) \Big],

where the first term is :math:`-\partial_\delta \Omega` of the Hartree-Fock grand potential
:math:`-\frac{1}{\beta} \sum_j \ln(1 + e^{-\beta(e_j - \mu)})` and the remainder (force_contribution_k_sigma minus its
static counterpart) is summed without tail fit (detail::matsubara_sum_of_remainder) and skipped for
:math:`\Sigma_\mathrm{dynamic} \equiv 0`. With :math:`\Sigma_\mathrm{dynamic} \approx \Sigma_1 / i\omega`, the remainder decays as
:math:`1/\omega^3` when :math:`\delta P P^\dagger + P \delta P^\dagger = 0` (orthonormal projectors); otherwise
:math:`\mathrm{tr}(G\, \delta(P^\dagger \Sigma_\mathrm{dynamic} P))` adds :math:`\mathrm{tr}[\Sigma_1 \delta(P P^\dagger)] / (i\omega)^2` and the
plain sum converges as 1/n_iw.

Parameters
----------
obe : {par_0}
   One-body elements (must contain delta_P projector derivatives).
mu : {par_1}
   Chemical potential.
Sigma_dynamic : {par_2}
   Dynamic part of the embedded self-energy.
Sigma_static : {par_3}
   Static part of the embedded self-energy (Hermitian).

Returns
-------
{ret_0}
   Force contributions as array of size [n_delta] where n_delta = n_atoms * 3.
)DOC",
   {{c2py::python_typename<const triqs::modest::one_body_elements_on_grid &>()},
    {c2py::python_typename<double>()},
    {c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>(),
     c2py::python_typename<const triqs::gfs::block_gf<triqs::mesh::dlr_imfreq, triqs::gfs::matrix_valued, nda::C_layout, 2> &>()},
    {c2py::python_typename<const nda::basic_array<
       nda::basic_array<std::complex<double>, 2, nda::C_layout, 'M', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>, 2,
       nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>> &>()}},
   {c2py::python_typename<nda::basic_array<double, 1, nda::C_layout, 'A', nda::heap_basic<nda::mem::mallocator<nda::mem::AddressSpace::Host>>>>()});
//--------------------- module function table  -----------------------------

// clang-format off
static PyMethodDef module_methods[] = {
   PMDF("density", 72b9059b),
   PMDF("density_nk", 4d29b457),
   PMDF("find_chemical_potential", 9f09ef1a),
   PMDF("force_contribution_k_sigma", 8d976065),
   PMDF("forces", 7ce29cd5),
   {nullptr, nullptr, 0, nullptr}  // Sentinel
};
// clang-format on

//--------------------- module struct & init error definition ------------

//// module doc directly in the code or "" if not present...
/// Or mandatory ?
static struct PyModuleDef module_def = {
   PyModuleDef_HEAD_INIT,
   "rho_and_mu", /* name of module */
   R"RAWDOC(Functions to calculate the total electron density of lattice Green's functions using different methods 
and methods for chemical potenital searching given a target density.

Calculate the total electronic density from the lattice Green's function and search for the chemical potential that gives a 
target electron count. We provide several algorithms optimized for speed and robustness. Due to the modularity you can also 
leverage external root finding routines to write a custom chemical potential search.
)RAWDOC",        /* module documentation, may be NULL */
   -1,           /* size of per-interpreter state of the module, or -1 if the module keeps state in global variables. */
   module_methods,
   NULL,
   NULL,
   NULL,
   NULL};

//--------------------- module init function -----------------------------

extern "C" __attribute__((visibility("default"))) PyObject *PyInit_rho_and_mu() {

  if (not c2py::check_python_version("rho_and_mu")) return NULL;

  // import numpy iff 'numpy/arrayobject.h' included
#ifdef Py_ARRAYOBJECT_H
  import_array();
#endif

  PyObject *m;

  m = PyModule_Create(&module_def);
  if (m == NULL) return NULL;

  if (not c2py::register_internal_types()) return NULL;
#define _add_type(T, N)                                                                                                                              \
  if (not c2py::add_type_object_to_main<T>(N, m)) return NULL

#undef _add_type

  return m;
}
#endif
// CLAIR_WRAP_GEN
