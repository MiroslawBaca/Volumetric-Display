cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(pov_ap_only)

target_include_directories(app PRIVATE include)

target_sources(app PRIVATE
  src/main.c
  src/app_state.c
  src/led_matrix.c
  src/pov.c
  src/wifi_ap.c
  src/http_server_app.c
  src/api.c
  src/content_model.c
)

# ---------------------------------------------------------------------------
# HTTP server resources
#
# Place HTTP_RESOURCE_DEFINE() descriptors for service "pov_service" into a dedicated iterable linker section.
# ---------------------------------------------------------------------------
zephyr_linker_sources(SECTIONS sections-rom.ld)
zephyr_linker_section(
  NAME  http_resource_desc_pov_service
  KVMA  RAM_REGION
  GROUP RODATA_REGION
)

# ---------------------------------------------------------------------------
# Static web UI
#
# Compress web/index.html and embed it as a generated C include file.
# ---------------------------------------------------------------------------
set(gen_dir ${ZEPHYR_BINARY_DIR}/include/generated/)
set(source_file_index web/index.html)
generate_inc_file_for_target(app ${source_file_index} ${gen_dir}/index.html.gz.inc --gzip)
