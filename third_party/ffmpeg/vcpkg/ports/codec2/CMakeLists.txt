cmake_minimum_required(VERSION 3.20)
project(codec2 LANGUAGES C)

add_compile_definitions(_USE_MATH_DEFINES "GIT_HASH=\"release\"")
add_executable(generate_codebook src/generate_codebook.c)

# Each codebook is a C file written from tables of numbers.
set(tables "${CMAKE_CURRENT_SOURCE_DIR}/src/codebook")
set(codebooks)
function(add_codebook file variable)
    list(TRANSFORM ARGN PREPEND "${tables}/")
    list(TRANSFORM ARGN APPEND ".txt")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${file}.c")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND generate_codebook ${variable} ${ARGN} > "${output}"
        DEPENDS generate_codebook ${ARGN})
    set(codebooks ${codebooks} "${output}" PARENT_SCOPE)
endfunction()
add_codebook(codebook lsp_cb lsp1 lsp2 lsp3 lsp4 lsp5 lsp6 lsp7 lsp8 lsp9 lsp10)
add_codebook(codebookd lsp_cbd dlsp1 dlsp2 dlsp3 dlsp4 dlsp5 dlsp6 dlsp7 dlsp8 dlsp9 dlsp10)
add_codebook(codebookjmv lsp_cbjmv lspjmv1 lspjmv2 lspjmv3)
add_codebook(codebookge ge_cb gecb)
add_codebook(codebooknewamp1 newamp1vq_cb train_120_1 train_120_2)
add_codebook(codebooknewamp1_energy newamp1_energy_cb newamp1_energy_q)
add_codebook(codebooknewamp2 newamp2vq_cb codes_450)
add_codebook(codebooknewamp2_energy newamp2_energy_cb newamp2_energy_q)

set(sources
    codec2 codec2_fft dump interp kiss_fft kiss_fftr lpc lsp mbest newamp1 nlp pack phase postfilter quantise sine)
list(TRANSFORM sources PREPEND "src/")
list(TRANSFORM sources APPEND ".c")
add_library(codec2 STATIC ${sources} ${codebooks})
target_include_directories(codec2 PRIVATE src include)
set_target_properties(codec2 PROPERTIES C_STANDARD 11)

install(TARGETS codec2 ARCHIVE DESTINATION lib)
install(FILES src/codec2.h include/codec2/version.h DESTINATION include/codec2)
