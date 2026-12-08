ifneq ($(strip $(PREPARATION_ROOT)),)
include make/preparation.mk
else
# === Config ===
.DEFAULT_GOAL := all
CC := cc
LLVM_CONFIG := llvm-config

LLVM_CFLAGS := $(shell $(LLVM_CONFIG) --cflags)
LLVM_LDFLAGS := $(shell $(LLVM_CONFIG) --ldflags)
LLVM_LIBS := $(shell $(LLVM_CONFIG) --libs core native nativecodegen x86codegen passes)

CODEGEN_DEBUG ?= 0
CODEGEN_TRACE ?= 0
PARSER_DEBUG ?= 0
DISABLE_CODEGEN ?= 0
BUILD_PROFILE ?= unsanitized
SHIM_MODE ?= off
SHARED_ROOT ?= third_party/codework_shared
SYS_SHIMS_DIR ?= $(SHARED_ROOT)/sys_shims
CORE_BASE_DIR ?= $(SHARED_ROOT)/core/core_base
CORE_IO_DIR ?= $(SHARED_ROOT)/core/core_io
CORE_DATA_DIR ?= $(SHARED_ROOT)/core/core_data
CORE_PACK_DIR ?= $(SHARED_ROOT)/core/core_pack
SYS_SHIMS_OVERLAY := $(abspath $(SYS_SHIMS_DIR)/overlay/include)
SYS_SHIMS_INCLUDE := $(abspath $(SYS_SHIMS_DIR)/include)
SHIM_PROFILE_ID := shim_profile_lang_frontend_shadow_v1
SHIM_PROFILE_VERSION := 1

CODEGEN_DEFS :=
ifeq ($(CODEGEN_DEBUG),1)
CODEGEN_DEFS += -DCODEGEN_DEBUG
endif
ifeq ($(CODEGEN_TRACE),1)
CODEGEN_DEFS += -DCODEGEN_TRACE
endif

PARSER_DEFS :=
ifeq ($(PARSER_DEBUG),1)
PARSER_DEFS += -DPARSER_DEBUG
endif

FISICS_MEMCHECK_RUNTIME_RELPATH ?= build/$(BUILD_PROFILE)/libfisics_memcheck_runtime.a
BASE_CFLAGS = -Wall -Wextra -Wpedantic $(LLVM_CFLAGS) $(CODEGEN_DEFS) $(PARSER_DEFS) -DDEFAULT_INCLUDE_PATHS=\"$(DEFAULT_INCLUDE_PATHS)\" -DFISICS_VERSION=\"$(RELEASE_VERSION)\" -DFISICS_MEMCHECK_RUNTIME_RELPATH=\"$(FISICS_MEMCHECK_RUNTIME_RELPATH)\"
BASE_LDFLAGS := $(LLVM_LDFLAGS) $(LLVM_LIBS) -pthread
ifneq ($(shell uname -s),Darwin)
BASE_LDFLAGS += -lcrypto
endif

ifeq ($(BUILD_PROFILE),sanitized)
PROFILE_CFLAGS := -g3 -O0 -fno-omit-frame-pointer -fsanitize=address,undefined
PROFILE_LDFLAGS := -fsanitize=address,undefined
else ifeq ($(BUILD_PROFILE),unsanitized)
PROFILE_CFLAGS := -O3 -DNDEBUG
PROFILE_LDFLAGS :=
else
$(error Unsupported BUILD_PROFILE '$(BUILD_PROFILE)' (expected unsanitized or sanitized))
endif

CFLAGS = $(BASE_CFLAGS) $(PROFILE_CFLAGS)
LDFLAGS := $(BASE_LDFLAGS) $(PROFILE_LDFLAGS)
DEPFLAGS := -MMD -MP

INCLUDES := -Isrc -Isrc/Lexer -Isrc/Parser -Isrc/Syntax -Isrc/Syntax/Expr -Isrc/Syntax/Decls -Isrc/CodeGen -Isrc/CodeGen/Expr -I$(CORE_BASE_DIR)/include -I$(CORE_IO_DIR)/include -I$(CORE_DATA_DIR)/include -I$(CORE_PACK_DIR)/include
SRC_DIR := src
BUILD_DIR := build/$(BUILD_PROFILE)
BIN := fisics
INCLUDE_PATHS_BASE := include
INCLUDE_PATHS ?= $(INCLUDE_PATHS_BASE)
ifeq ($(SHIM_MODE),shadow)
INCLUDE_PATHS := $(SYS_SHIMS_OVERLAY):$(SYS_SHIMS_INCLUDE):$(INCLUDE_PATHS_BASE)
BIN := fisics_shim_shadow
endif
DEFAULT_INCLUDE_PATHS := $(if $(INCLUDE_PATHS),$(INCLUDE_PATHS),include)
EXAMPLES_DIR := examples
EXAMPLES_BUILD_DIR := build/examples
EXAMPLES_PROJECTS_DIR := $(EXAMPLES_DIR)/projects
EXAMPLE_PROJECT ?= $(NAME)
EXAMPLE_CASE ?= $(CASE)
MEMCHECK_RUNTIME_DIR := runtime/memory_check
MEMCHECK_RUNTIME_BUILD_DIR := $(BUILD_DIR)/runtime/memory_check
MEMCHECK_RUNTIME_SRC := $(MEMCHECK_RUNTIME_DIR)/fisics_memcheck_runtime.c
MEMCHECK_RUNTIME_OBJ := $(MEMCHECK_RUNTIME_BUILD_DIR)/fisics_memcheck_runtime.o
MEMCHECK_RUNTIME_LIB := $(BUILD_DIR)/libfisics_memcheck_runtime.a
RELEASE_VERSION_FILE ?= VERSION
RELEASE_VERSION ?= $(strip $(shell cat "$(RELEASE_VERSION_FILE)" 2>/dev/null))
ifeq ($(RELEASE_VERSION),)
RELEASE_VERSION := 0.1.0
endif
RELEASE_CHANNEL ?= stable
RELEASE_PLATFORM ?= macOS
RELEASE_ARCH ?= arm64
ifeq ($(RELEASE_PLATFORM),macOS)
RELEASE_LLVM_LIBS_RAW := $(shell $(LLVM_CONFIG) --link-static --libs core native nativecodegen x86codegen passes --system-libs)
RELEASE_ZSTD_STATIC ?= $(shell pkg-config --variable=libdir libzstd 2>/dev/null)/libzstd.a
RELEASE_LLVM_LIBS := $(subst -lzstd,$(RELEASE_ZSTD_STATIC),$(RELEASE_LLVM_LIBS_RAW))
RELEASE_LINK_FLAGS := -lc++ -Wl,-dead_strip_dylibs
else
RELEASE_LLVM_LIBS := $(LLVM_LIBS)
RELEASE_LINK_FLAGS :=
endif
RELEASE_BASENAME := fisiCs-$(RELEASE_VERSION)-$(RELEASE_PLATFORM)-$(RELEASE_ARCH)-$(RELEASE_CHANNEL)
RELEASE_ROOT ?= build/release
RELEASE_STAGE_ROOT := $(RELEASE_ROOT)/stage
RELEASE_STAGE_DIR := $(RELEASE_STAGE_ROOT)/$(RELEASE_BASENAME)
RELEASE_BIN := $(RELEASE_STAGE_DIR)/bin/fisics
RELEASE_RUNTIME := $(RELEASE_STAGE_DIR)/lib/fisics/libfisics_memcheck_runtime.a
RELEASE_ARTIFACT_ZIP := $(RELEASE_ROOT)/$(RELEASE_BASENAME).zip
RELEASE_ARTIFACT_TGZ := $(RELEASE_ROOT)/$(RELEASE_BASENAME).tar.gz
RELEASE_MANIFEST := $(RELEASE_ROOT)/$(RELEASE_BASENAME).manifest.txt
RELEASE_ZIP_MANIFEST := $(RELEASE_ARTIFACT_ZIP).manifest.txt
RELEASE_TGZ_MANIFEST := $(RELEASE_ARTIFACT_TGZ).manifest.txt
RELEASE_SHA256 := $(RELEASE_ROOT)/$(RELEASE_BASENAME).sha256
RELEASE_TGZ_SHA256 := $(RELEASE_ARTIFACT_TGZ).sha256
RELEASE_NOTARY_LOG := $(RELEASE_ROOT)/$(RELEASE_BASENAME).notary.json
RELEASE_PKG_ROOT := $(RELEASE_ROOT)/pkgroot
RELEASE_PKG := $(RELEASE_ROOT)/$(RELEASE_BASENAME).pkg
RELEASE_BRIDGE_DIR := $(RELEASE_ROOT)/bridge/$(RELEASE_BASENAME)
RELEASE_PUBLIC_BASE_URL ?= https://downloads.example.com/fisiCs
RELEASE_TAP_REPO ?= owner/homebrew-fisics
RELEASE_HOMEPAGE ?= https://github.com/owner/fisiCs
RELEASE_VPS_TARGET ?= user@example.com
RELEASE_VPS_ROOT ?= /var/www/downloads/fisiCs
INSTALL_PREFIX ?= /usr/local
PKG_IDENTIFIER ?= com.cosm.fisics
APPLE_TEAM_ID ?=
APPLE_SIGN_IDENTITY ?=
APPLE_NOTARY_PROFILE ?=
APPLE_INSTALLER_IDENTITY ?=

# === Step 1: Ensure all objects depend on keyword_lookup.c ===
# The keyword lookup implementation is committed source code.
$(BUILD_DIR)/%.o: src/Lexer/keyword_lookup.c

# === Step 2: Find all .c files and create .o list ===
SRCS := $(shell find $(SRC_DIR) -name '*.c')
SRCS += src/Lexer/keyword_lookup.c

SRCS += src/Preprocessor/include_resolver.c
CORE_BASE_SRCS := $(CORE_BASE_DIR)/src/core_base.c
CORE_IO_SRCS := $(CORE_IO_DIR)/src/core_io.c
CORE_DATA_SRCS := $(CORE_DATA_DIR)/src/core_data.c
CORE_PACK_SRCS := $(CORE_PACK_DIR)/src/core_pack.c

OBJS := $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SRCS))
CORE_BASE_OBJS := $(patsubst $(CORE_BASE_DIR)/src/%.c,$(BUILD_DIR)/core_base/%.o,$(CORE_BASE_SRCS))
CORE_IO_OBJS := $(patsubst $(CORE_IO_DIR)/src/%.c,$(BUILD_DIR)/core_io/%.o,$(CORE_IO_SRCS))
CORE_DATA_OBJS := $(patsubst $(CORE_DATA_DIR)/src/%.c,$(BUILD_DIR)/core_data/%.o,$(CORE_DATA_SRCS))
CORE_PACK_OBJS := $(patsubst $(CORE_PACK_DIR)/src/%.c,$(BUILD_DIR)/core_pack/%.o,$(CORE_PACK_SRCS))
OBJS += $(CORE_BASE_OBJS) $(CORE_IO_OBJS) $(CORE_DATA_OBJS) $(CORE_PACK_OBJS)
DEPS := $(OBJS:.o=.d)
LIB_FRONTEND := libfisics_frontend.a
# Include codegen in the archive so downstream IDEs don’t see undefined symbols.
FRONTEND_OBJS := $(filter-out $(BUILD_DIR)/main.o $(BUILD_DIR)/Compiler/object_emit.o,$(OBJS))
# Only keep the object emitter separate for the CLI binary.
BACKEND_OBJS := $(BUILD_DIR)/Compiler/object_emit.o

# === Default Target ===
all: $(BIN) $(MEMCHECK_RUNTIME_LIB)

# Frontend-only targets
.PHONY: frontend frontend-clean frontend-rebuild frontend-rebuild-local frontend-rebuild-ide \
        frontend-sanitized frontend-unsanitized frontend-both
frontend: $(LIB_FRONTEND)
frontend-sanitized:
	@$(MAKE) BUILD_PROFILE=sanitized LIB_FRONTEND=libfisics_frontend_sanitized.a frontend
frontend-unsanitized:
	@$(MAKE) BUILD_PROFILE=unsanitized LIB_FRONTEND=libfisics_frontend_unsanitized.a frontend
frontend-both: frontend-unsanitized frontend-sanitized
frontend-clean:
	@echo "Cleaning frontend library..."
	rm -f $(LIB_FRONTEND)
	rm -f $(FRONTEND_OBJS)
frontend-rebuild-local: frontend-clean frontend
frontend-rebuild-ide: frontend-both
	@cp -f libfisics_frontend_unsanitized.a libfisics_frontend.a
	@echo "Refreshed frontend IDE archives: libfisics_frontend_unsanitized.a, libfisics_frontend_sanitized.a"
frontend-rebuild: frontend-rebuild-ide

# Frontend static library (reusable by IDE)
$(LIB_FRONTEND): $(FRONTEND_OBJS)
	@echo "Archiving $@..."
	ar rcs $@ $^

# === Link object files into final binary ===
$(BIN): $(LIB_FRONTEND) $(BUILD_DIR)/main.o $(BACKEND_OBJS)
	@echo "Linking $@..."
	$(CC) $(BUILD_DIR)/main.o $(BACKEND_OBJS) $(LIB_FRONTEND) -o $@ $(LDFLAGS)

# === Compile each .c file into .o only if changed ===
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(RELEASE_VERSION_FILE)
	@mkdir -p $(dir $@)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/core_base/%.o: $(CORE_BASE_DIR)/src/%.c $(RELEASE_VERSION_FILE)
	@mkdir -p $(dir $@)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/core_io/%.o: $(CORE_IO_DIR)/src/%.c $(RELEASE_VERSION_FILE)
	@mkdir -p $(dir $@)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/core_data/%.o: $(CORE_DATA_DIR)/src/%.c $(RELEASE_VERSION_FILE)
	@mkdir -p $(dir $@)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

$(BUILD_DIR)/core_pack/%.o: $(CORE_PACK_DIR)/src/%.c $(RELEASE_VERSION_FILE)
	@mkdir -p $(dir $@)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) $(DEPFLAGS) $(INCLUDES) -c $< -o $@

# The archive links into generated programs, which do not link sanitizer libraries.
MEMCHECK_RUNTIME_CFLAGS = $(filter-out -fsanitize=%,$(PROFILE_CFLAGS))
$(MEMCHECK_RUNTIME_OBJ): $(MEMCHECK_RUNTIME_SRC) $(MEMCHECK_RUNTIME_DIR)/fisics_memcheck_runtime.h makefile
	@mkdir -p $(dir $@)
	@echo "Compiling memory-check runtime support..."
	$(CC) -Wall -Wextra -Wpedantic $(MEMCHECK_RUNTIME_CFLAGS) $(DEPFLAGS) -I$(MEMCHECK_RUNTIME_DIR) -c $< -o $@

$(MEMCHECK_RUNTIME_LIB): $(MEMCHECK_RUNTIME_OBJ)
	@echo "Archiving memory-check runtime support..."
	ar rcs $@ $^

runtime-memory-check: $(MEMCHECK_RUNTIME_LIB)

runtime-clean:
	@echo "Cleaning runtime support artifacts..."
	rm -rf "$(BUILD_DIR)/runtime" "$(MEMCHECK_RUNTIME_LIB)"

-include $(DEPS)

# === Clean: remove binary + build artifacts ===
clean:
	@echo "Cleaning..."
	rm -rf build $(BIN) $(LIB_FRONTEND) libfisics_frontend_unsanitized.a libfisics_frontend_sanitized.a

release-clean:
	@echo "Cleaning release artifacts..."
	rm -rf $(RELEASE_ROOT)

release-contract:
	@echo "Release contract"
	@echo "  version:      $(RELEASE_VERSION)"
	@echo "  channel:      $(RELEASE_CHANNEL)"
	@echo "  platform:     $(RELEASE_PLATFORM)"
	@echo "  arch:         $(RELEASE_ARCH)"
	@echo "  basename:     $(RELEASE_BASENAME)"
	@echo "  stage dir:    $(RELEASE_STAGE_DIR)"
	@echo "  zip artifact: $(RELEASE_ARTIFACT_ZIP)"
	@echo "  tgz artifact: $(RELEASE_ARTIFACT_TGZ)"
	@echo "  notary log:   $(RELEASE_NOTARY_LOG)"

release-adapter-contract-test:
	@python3 -B tests/integration/test_release_adapter_contract.py

release-build-clean:
	@echo "Cleaning compiler outputs while preserving retained release evidence..."
	@rm -rf "build/unsanitized" "build/sanitized"
	@rm -f fisics fisics_shim_shadow libfisics_frontend.a \
		libfisics_frontend_unsanitized.a libfisics_frontend_sanitized.a

include make/release-isolated.mk

release-stage: release-build
	@echo "Staging release tree..."
	@bash scripts/verify_release_tree.sh README.md AGENTS.md LICENSE docs examples compilation include tools/graph_predecessor.py
	@rm -rf "$(RELEASE_STAGE_DIR)"
	@mkdir -p "$(RELEASE_STAGE_DIR)/bin" "$(RELEASE_STAGE_DIR)/lib/fisics"
	@cp -f "$(RELEASE_BUILD_BIN)" "$(RELEASE_BIN)"
	@cp -f "$(RELEASE_BUILD_RUNTIME)" "$(RELEASE_RUNTIME)"
	@cp -f README.md AGENTS.md LICENSE "$(RELEASE_STAGE_DIR)/"
	@cp -R docs examples compilation include "$(RELEASE_STAGE_DIR)/"
	@mkdir -p "$(RELEASE_STAGE_DIR)/tools"
	@cp tools/graph_predecessor.py "$(RELEASE_STAGE_DIR)/tools/"
	@python3 -B tools/matrix_flow/developer_kit.py --compiler-root "$(CURDIR)" --out "$(RELEASE_STAGE_DIR)/developer"
	@rm -rf "$(RELEASE_STAGE_DIR)/compilation/out"
	@find "$(RELEASE_STAGE_DIR)/examples" -type d -name build -prune -exec rm -rf {} +
	@printf "name=fisiCs\nversion=%s\nchannel=%s\nplatform=%s\narch=%s\n" \
		"$(RELEASE_VERSION)" "$(RELEASE_CHANNEL)" "$(RELEASE_PLATFORM)" "$(RELEASE_ARCH)" \
		> "$(RELEASE_STAGE_DIR)/release_metadata.env"
	@chmod 755 "$(RELEASE_BIN)"

release-manifest-from-stage:
	@bash scripts/verify_release_tree.sh "$(RELEASE_STAGE_DIR)"
	@echo "Generating release manifest..."
	@mkdir -p "$(RELEASE_ROOT)"
	@{ \
		echo "# manifest $(RELEASE_BASENAME)"; \
		echo "# generated=$$(date -u +%Y-%m-%dT%H:%M:%SZ)"; \
	} > "$(RELEASE_MANIFEST)"
	@(cd "$(RELEASE_STAGE_ROOT)" && \
		find "$(RELEASE_BASENAME)" -type f | sort | while read -r rel; do \
			shasum -a 256 "$$rel"; \
		done) >> "$(RELEASE_MANIFEST)"

release-manifest: release-stage release-manifest-from-stage

release-archive-zip-from-stage: release-manifest-from-stage
	@echo "Creating zip artifact..."
	@mkdir -p "$(RELEASE_ROOT)"
	@rm -f "$(RELEASE_ARTIFACT_ZIP)"
	@bash scripts/create_release_zip.sh "$(RELEASE_STAGE_ROOT)" "$(RELEASE_BASENAME)" "$(abspath $(RELEASE_ARTIFACT_ZIP))"
	@shasum -a 256 "$(RELEASE_ARTIFACT_ZIP)" > "$(RELEASE_SHA256)"
	@echo "Created $(RELEASE_ARTIFACT_ZIP)"

release-archive-zip: release-stage release-archive-zip-from-stage

release-archive-tgz-from-stage: release-manifest-from-stage
	@echo "Creating tar.gz artifact..."
	@mkdir -p "$(RELEASE_ROOT)"
	@rm -f "$(RELEASE_ARTIFACT_TGZ)"
	@COPYFILE_DISABLE=1 tar -C "$(RELEASE_STAGE_ROOT)" -czf "$(RELEASE_ARTIFACT_TGZ)" "$(RELEASE_BASENAME)"
	@shasum -a 256 "$(RELEASE_ARTIFACT_TGZ)" > "$(RELEASE_TGZ_SHA256)"
	@echo "Created $(RELEASE_ARTIFACT_TGZ)"

release-archive-tgz: release-stage release-archive-tgz-from-stage

release-archive: release-stage release-archive-zip-from-stage release-archive-tgz-from-stage

release-sign: release-stage
	@if [ -z "$(APPLE_SIGN_IDENTITY)" ]; then \
		echo "ERROR: APPLE_SIGN_IDENTITY is required for release-sign"; \
		exit 2; \
	fi
	@echo "Signing release binary with identity: $(APPLE_SIGN_IDENTITY)"
	@codesign --force --options runtime --timestamp --sign "$(APPLE_SIGN_IDENTITY)" "$(RELEASE_BIN)"
	@codesign --verify --verbose=2 "$(RELEASE_BIN)"
	@$(MAKE) release-archive-zip-from-stage release-archive-tgz-from-stage
	@echo "release-sign complete."

release-notarize: release-sign
	@test -n "$(APPLE_TEAM_ID)" || { echo "APPLE_TEAM_ID is required for release-notarize" >&2; exit 2; }
	@if [ -z "$(APPLE_NOTARY_PROFILE)" ]; then \
		echo "ERROR: APPLE_NOTARY_PROFILE is required for release-notarize"; \
		exit 2; \
	fi
	@echo "Submitting archive for notarization..."
	@xcrun notarytool submit "$(RELEASE_ARTIFACT_ZIP)" --keychain-profile "$(APPLE_NOTARY_PROFILE)" --wait --output-format json > "$(RELEASE_NOTARY_LOG)"
	@python3 scripts/finalize_authenticated_cli_release.py \
		--stage-dir "$(RELEASE_STAGE_DIR)" \
		--expected-team-id "$(APPLE_TEAM_ID)" \
		--zip "$(RELEASE_ARTIFACT_ZIP)" \
		--tar-gz "$(RELEASE_ARTIFACT_TGZ)" \
		--zip-checksum "$(RELEASE_SHA256)" \
		--tar-gz-checksum "$(RELEASE_TGZ_SHA256)" \
		--zip-manifest "$(RELEASE_ZIP_MANIFEST)" \
		--tar-gz-manifest "$(RELEASE_TGZ_MANIFEST)" \
		--compat-manifest "$(RELEASE_MANIFEST)" \
		--notary-json "$(RELEASE_NOTARY_LOG)" \
		--notary-profile "$(APPLE_NOTARY_PROFILE)" \
		--version "$(RELEASE_VERSION)" \
		--platform "$(RELEASE_PLATFORM)" \
		--arch "$(RELEASE_ARCH)" \
		--channel "$(RELEASE_CHANNEL)"
	@echo "Notarization response saved to $(RELEASE_NOTARY_LOG)"

release-verify:
	@echo "Verifying release bundle..."
	@test -x "$(RELEASE_BIN)"
	@test -f "$(RELEASE_RUNTIME)"
	@test -f "$(RELEASE_ARTIFACT_ZIP)"
	@test -f "$(RELEASE_ARTIFACT_TGZ)"
	@test -f "$(RELEASE_SHA256)"
	@test -f "$(RELEASE_TGZ_SHA256)"
	@bash scripts/verify_release_portability.sh "$(RELEASE_BIN)" "$(RELEASE_PLATFORM)"
	@if [ "$(RELEASE_PLATFORM)" = "macOS" ]; then \
		codesign --verify --deep --strict --verbose=2 "$(RELEASE_BIN)"; \
	fi
	@spctl --assess --type execute --verbose=4 "$(RELEASE_BIN)" || \
		echo "note: spctl may reject raw CLI binaries as non-app; use notarization status + codesign verification for release gate."
	@shasum -a 256 -c "$(RELEASE_SHA256)"
	@shasum -a 256 -c "$(RELEASE_TGZ_SHA256)"
	@bash scripts/verify_release_archives.sh \
		"$(RELEASE_STAGE_DIR)" \
		"$(RELEASE_ARTIFACT_ZIP)" \
		"$(RELEASE_ARTIFACT_TGZ)" \
		"$(RELEASE_PLATFORM)"
	@echo "release-verify complete."

release-verify-authenticated: release-verify
	@if [ -z "$(APPLE_NOTARY_PROFILE)" ]; then \
		echo "ERROR: APPLE_NOTARY_PROFILE is required for release-verify-authenticated"; \
		exit 2; \
	fi
	@python3 scripts/finalize_authenticated_cli_release.py \
		--verify-only \
		--stage-dir "$(RELEASE_STAGE_DIR)" \
		--expected-team-id "$(APPLE_TEAM_ID)" \
		--zip "$(RELEASE_ARTIFACT_ZIP)" \
		--tar-gz "$(RELEASE_ARTIFACT_TGZ)" \
		--zip-checksum "$(RELEASE_SHA256)" \
		--tar-gz-checksum "$(RELEASE_TGZ_SHA256)" \
		--zip-manifest "$(RELEASE_ZIP_MANIFEST)" \
		--tar-gz-manifest "$(RELEASE_TGZ_MANIFEST)" \
		--compat-manifest "$(RELEASE_MANIFEST)" \
		--notary-json "$(RELEASE_NOTARY_LOG)" \
		--notary-profile "$(APPLE_NOTARY_PROFILE)" \
		--version "$(RELEASE_VERSION)" \
		--platform "$(RELEASE_PLATFORM)" \
		--arch "$(RELEASE_ARCH)" \
		--channel "$(RELEASE_CHANNEL)"

release-pkg: release-sign
	@if [ -z "$(APPLE_INSTALLER_IDENTITY)" ]; then \
		echo "ERROR: APPLE_INSTALLER_IDENTITY is required for release-pkg"; \
		echo "Expected: Developer ID Installer: <Name> (<TEAMID>)"; \
		exit 2; \
	fi
	@echo "Building installer pkg..."
	@rm -rf "$(RELEASE_PKG_ROOT)"
	@mkdir -p "$(RELEASE_PKG_ROOT)$(INSTALL_PREFIX)/bin" \
		"$(RELEASE_PKG_ROOT)$(INSTALL_PREFIX)/lib/fisics" "$(RELEASE_ROOT)"
	@cp -f "$(RELEASE_BIN)" "$(RELEASE_PKG_ROOT)$(INSTALL_PREFIX)/bin/fisics"
	@cp -f "$(RELEASE_RUNTIME)" \
		"$(RELEASE_PKG_ROOT)$(INSTALL_PREFIX)/lib/fisics/libfisics_memcheck_runtime.a"
	@pkgbuild --root "$(RELEASE_PKG_ROOT)" \
		--identifier "$(PKG_IDENTIFIER)" \
		--version "$(RELEASE_VERSION)" \
		--install-location "/" \
		"$(RELEASE_PKG).unsigned"
	@productsign --sign "$(APPLE_INSTALLER_IDENTITY)" "$(RELEASE_PKG).unsigned" "$(RELEASE_PKG)"
	@rm -f "$(RELEASE_PKG).unsigned"
	@echo "Built $(RELEASE_PKG)"

release-all: release-contract release-archive release-verify

release-bridge-prepare: release-archive release-verify
	@RELEASE_ROOT="$(RELEASE_ROOT)" \
	RELEASE_BASENAME="$(RELEASE_BASENAME)" \
	RELEASE_VERSION="$(RELEASE_VERSION)" \
	RELEASE_CHANNEL="$(RELEASE_CHANNEL)" \
	RELEASE_PLATFORM="$(RELEASE_PLATFORM)" \
	RELEASE_ARCH="$(RELEASE_ARCH)" \
	RELEASE_ARTIFACT_ZIP="$(RELEASE_ARTIFACT_ZIP)" \
	RELEASE_ARTIFACT_TGZ="$(RELEASE_ARTIFACT_TGZ)" \
	RELEASE_MANIFEST="$(RELEASE_MANIFEST)" \
	RELEASE_SHA256="$(RELEASE_SHA256)" \
	RELEASE_TGZ_SHA256="$(RELEASE_TGZ_SHA256)" \
	RELEASE_NOTARY_LOG="$(RELEASE_NOTARY_LOG)" \
	RELEASE_PUBLIC_BASE_URL="$(RELEASE_PUBLIC_BASE_URL)" \
	RELEASE_TAP_REPO="$(RELEASE_TAP_REPO)" \
	RELEASE_HOMEPAGE="$(RELEASE_HOMEPAGE)" \
	RELEASE_VPS_TARGET="$(RELEASE_VPS_TARGET)" \
	RELEASE_VPS_ROOT="$(RELEASE_VPS_ROOT)" \
	./scripts/release_bridge_prepare.sh

release-bridge-verify:
	@test -f "$(RELEASE_BRIDGE_DIR)/release_index.json"
	@test -f "$(RELEASE_BRIDGE_DIR)/homebrew/fisics.rb"
	@test -f "$(RELEASE_BRIDGE_DIR)/ide/fisics_compiler_discovery_contract.md"
	@test -f "$(RELEASE_BRIDGE_DIR)/publish/upload_commands.sh"
	@test -f "$(RELEASE_BRIDGE_DIR)/publish/release_publish_checklist.md"
	@test -f "$(RELEASE_BRIDGE_DIR)/artifacts/$(RELEASE_BASENAME).zip"
	@test -f "$(RELEASE_BRIDGE_DIR)/artifacts/$(RELEASE_BASENAME).tar.gz"
	@test -f "$(RELEASE_BRIDGE_DIR)/artifacts/$(RELEASE_BASENAME).manifest.txt"
	@test -f "$(RELEASE_BRIDGE_DIR)/artifacts/$(RELEASE_BASENAME).sha256"
	@test -f "$(RELEASE_BRIDGE_DIR)/artifacts/$(RELEASE_BASENAME).tar.gz.sha256"
	@echo "release-bridge-verify complete."

release-bridge: release-bridge-prepare release-bridge-verify
	@echo "release-bridge complete."

integration-compile-only: $(BIN)
	@./tests/integration/compile_only.sh ./$(BIN)

integration-compile-link: $(BIN)
	@./tests/integration/compile_and_link.sh ./$(BIN)

integration-diags-pack: $(BIN)
	@FISICS_TEST_SHARED_ROOT="$(abspath $(SHARED_ROOT))" ./tests/integration/run_emit_diags_pack.sh ./$(BIN)

integration-diags-json-metadata: $(BIN)
	@bash ./tests/integration/run_emit_diags_json_metadata.sh ./$(BIN)

integration-direct-diag-json-metadata: $(BIN)
	@bash ./tests/integration/run_direct_diag_json_metadata.sh ./$(BIN)

integration-include-stack-diag-json: $(BIN)
	@bash ./tests/integration/run_include_stack_diag_json.sh ./$(BIN)

integration-macro-trace-diag-json: $(BIN)
	@bash ./tests/integration/run_macro_trace_diag_json.sh ./$(BIN)

integration-diagnostic-explain-cli: $(BIN)
	@bash ./tests/integration/run_diagnostic_explain_cli.sh ./$(BIN)

integration-units-frame-recovery-contracts: $(BIN)
	@python3 -B tests/integration/run_units_frame_recovery_contracts.py --compiler "$(BIN)"

integration-units-frame-boundary-contracts: $(BIN)
	@python3 -B tests/integration/run_units_frame_boundary_contracts.py --compiler "$(BIN)"

integration-units-frame-local-contracts: $(BIN)
	@python3 tests/integration/run_units_frame_local_contracts.py --compiler "$(BIN)"

integration-units-math-contracts: $(BIN)
	@python3 tests/integration/run_units_math_contracts.py --compiler "$(BIN)"

integration-units-sqrt-contracts: $(BIN)
	@python3 tests/integration/run_units_sqrt_contracts.py --compiler "$(BIN)"

integration-units-access-contracts: $(BIN)
	@python3 tests/integration/run_units_access_contracts.py --compiler "$(BIN)"

integration-units-return-contracts: $(BIN)
	@python3 tests/integration/run_units_return_contracts.py --compiler "$(BIN)"

integration-units-diag-json-details: $(BIN)
	@bash ./tests/integration/run_units_diag_json_details.sh ./$(BIN)

integration-std-atomic: $(BIN)
	@./tests/integration/run_std_atomic.sh ./$(BIN)

integration-std-atomic-link: $(BIN)
	@./tests/integration/run_std_atomic_link.sh ./$(BIN)

integration-compat-routing: $(BIN)
	@bash ./tests/integration/run_compat_routing.sh ./$(BIN)

integration-overlay-units-scaffold: $(BIN)
	@bash ./tests/integration/run_overlay_units_scaffold.sh ./$(BIN)

integration-overlay-semantic-metadata: $(BIN)
	@bash ./tests/integration/run_overlay_semantic_metadata.sh ./$(BIN)

integration-overlay-memory-check-contract: $(BIN)
	@bash ./tests/integration/run_overlay_memory_check_contract.sh ./$(BIN)

integration-memory-check-runtime-skeleton: $(MEMCHECK_RUNTIME_LIB)
	@bash ./tests/integration/run_memory_check_runtime_skeleton.sh "$(MEMCHECK_RUNTIME_LIB)" "$(MEMCHECK_RUNTIME_DIR)"

integration-memory-check-codegen-direct-calls: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@bash ./tests/integration/run_memory_check_codegen_direct_calls.sh ./$(BIN) "$(MEMCHECK_RUNTIME_LIB)"

integration-memory-check-driver-auto-link: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@bash ./tests/integration/run_memory_check_driver_auto_link.sh \
		./$(BIN) "$(abspath $(MEMCHECK_RUNTIME_LIB))"

integration-memory-check-canaries: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@bash ./tests/integration/run_memory_check_canaries.sh ./$(BIN)

integration-memory-check-json-report: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@bash ./tests/integration/run_memory_check_json_report.sh ./$(BIN)

memory-check-test: integration-overlay-memory-check-contract integration-memory-check-runtime-skeleton integration-memory-check-codegen-direct-calls integration-memory-check-driver-auto-link integration-memory-check-canaries integration-memory-check-json-report final-memory-check
	@echo "memory_check structured validation passed"

integration-examples-physics-units: $(BIN)
	@bash ./tests/integration/run_examples_physics_units.sh ./$(BIN)

integration-examples-semantic-metadata: $(BIN)
	@bash ./examples/semantic_metadata/run_basic.sh ./$(BIN)
	@bash ./examples/semantic_metadata/compare_compilers.sh ./$(BIN)
	@bash ./examples/semantic_metadata/run_hardware_project.sh "$(abspath $(BIN))" "$(abspath $(EXAMPLES_BUILD_DIR))/semantic_metadata/hardware_project"

integration-extension-portability-macros: $(BIN)
	@bash ./tests/integration/run_extension_portability_macros.sh ./$(BIN)

integration-build-graph-source-json: $(BIN)
	@bash ./tests/integration/run_build_graph_source_json.sh ./$(BIN)

integration-build-manifest-dry-run-json: $(BIN)
	@bash ./tests/integration/run_build_manifest_dry_run_json.sh ./$(BIN)

integration-build-manifest-compile-db: $(BIN)
	@bash ./tests/integration/run_build_manifest_compile_db.sh ./$(BIN)

integration-build-manifest-execute: $(BIN)
	@bash ./tests/integration/run_build_manifest_execute.sh ./$(BIN)

integration-cli-metadata: $(BIN)
	@bash ./tests/integration/run_cli_metadata.sh ./$(BIN)

integration-process-guard-security: $(BIN)
	@python3 -B ./tests/integration/run_process_guard_security.py ./$(BIN)

integration-cli-semantic-metadata: $(BIN)
	@bash ./tests/integration/run_semantic_metadata_json.sh ./$(BIN)

integration-esp-portable-c-contract:
	@python3 ./tests/integration/test_esp_portable_c_contract.py

integration-esp-portable-c: $(BIN) integration-esp-portable-c-contract
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_portable_c.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--contract ./tests/fixtures/esp_portable_c/e016_intake_v1.json \
		--build-root "$(abspath build/integration-esp-portable-c)"

integration-esp-semantic-physical-contract:
	@python3 ./tests/integration/test_esp_semantic_physical_contract.py

integration-esp-semantic-physical: $(BIN) integration-esp-portable-c-contract integration-esp-semantic-physical-contract
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_semantic_physical.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--contract ./tests/fixtures/esp_portable_c/e016_composition_v1.json \
		--build-root "$(abspath build/integration-esp-portable-c)"

integration-esp-hardware-compatibility-contract:
	@python3 ./tests/integration/test_esp_hardware_compatibility_contract.py

integration-esp-hardware-compatibility: $(BIN) integration-esp-portable-c-contract integration-esp-semantic-physical-contract integration-esp-hardware-compatibility-contract
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_hardware_compatibility.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--contract ./tests/fixtures/esp_portable_c/e016_hardware_v1.json \
		--build-root "$(abspath build/integration-esp-portable-c)"

integration-esp-deterministic-proof-contract:
	@python3 ./tests/integration/test_esp_deterministic_proof_contract.py

integration-esp-deterministic-proof: $(BIN) integration-esp-portable-c-contract integration-esp-semantic-physical-contract integration-esp-hardware-compatibility-contract integration-esp-deterministic-proof-contract
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_deterministic_proof.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--contract ./tests/fixtures/esp_portable_c/e016_proof_v1.json \
		--build-root "$(abspath build/integration-esp-portable-c)"

integration-esp-realization-evidence-contract:
	@python3 ./tests/integration/test_esp_realization_evidence_contract.py

integration-esp-realization-evidence: $(BIN) integration-esp-portable-c-contract integration-esp-semantic-physical-contract integration-esp-hardware-compatibility-contract integration-esp-deterministic-proof-contract integration-esp-realization-evidence-contract
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_realization_evidence.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--contract ./tests/fixtures/esp_portable_c/e016_realization_v1.json \
		--build-root "$(abspath build/integration-esp-portable-c)"

integration-esp-can-topology: $(BIN)
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_can_topology.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--fixture-root "$(abspath tests/fixtures/esp_can_topology_v1)" \
		--build-root "$(abspath build/integration-esp-can-topology)"

integration-esp-can-simulation: $(BIN)
	@test -n "$(ESP_WORK_ROOT)" || (echo "ERROR: set ESP_WORK_ROOT to the exact ESP_Work Git root" >&2; exit 2)
	@python3 ./tests/integration/run_esp_can_simulation.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--compiler "$(abspath $(BIN))" \
		--fixture-root "$(abspath tests/fixtures/esp_can_simulation_v1)" \
		--build-root "$(abspath build/integration-esp-can-simulation)"

.PHONY: integration-esp-aht20-binding
.PHONY: test-attachment-handoff
test-attachment-handoff: examples-semantic-hardware
	@FISICS_TEST_COMPILER="$(abspath $(BIN))" FISICS_EXAMPLES_BUILD_DIR="$(abspath $(EXAMPLES_BUILD_DIR))" python3 -B tests/integration/test_attachment_handoff.py
	@FISICS_TEST_COMPILER="$(abspath $(BIN))" FISICS_EXAMPLES_BUILD_DIR="$(abspath $(EXAMPLES_BUILD_DIR))" python3 -B tests/integration/test_attachment_physical_cases.py
	@FISICS_TEST_COMPILER="$(abspath $(BIN))" FISICS_EXAMPLES_BUILD_DIR="$(abspath $(EXAMPLES_BUILD_DIR))" python3 -B tests/integration/test_attachment_provenance.py

.PHONY: test-frozen-graph-inputs
test-frozen-graph-inputs: examples-semantic-hardware
	@FISICS_TEST_COMPILER="$(abspath $(BIN))" FISICS_EXAMPLES_BUILD_DIR="$(abspath $(EXAMPLES_BUILD_DIR))" python3 -B tests/integration/test_frozen_graph_inputs.py

# Source-receipt snapshot routing is a compiler reader contract, not an optional runtime test.
test: test-frozen-graph-inputs

integration-esp-aht20-binding: $(BIN)
	@test -n "$(ESP_WORK_ROOT)" -a -n "$(BINDING_OUT)" || (echo "ERROR: set ESP_WORK_ROOT and a new BINDING_OUT directory" >&2; exit 2)
	@python3 -B ./tests/integration/run_esp_aht20_binding.py --esp-work-root "$(ESP_WORK_ROOT)" --compiler "$(abspath $(BIN))" --out "$(BINDING_OUT)"
	@FISICS_TEST_COMPILER="$(abspath $(BIN))" python3 -B ./tests/integration/test_esp_aht20_binding.py

integration-esp-can-transport: integration-esp-can-simulation
	@python3 ./tests/integration/run_esp_can_transport.py \
		--fixture-root "$(abspath tests/fixtures/esp_can_transport_v1)" \
		--build-root "$(abspath build/integration-esp-can-transport)" \
		--observation "$(abspath build/integration-esp-can-simulation/simulated-observation.json)" \
		--pass3-receipt "$(abspath build/integration-esp-can-simulation/receipt.json)"

integration-esp-can-receiver: integration-esp-can-transport
	@python3 ./tests/integration/run_esp_can_receiver.py \
		--fixture-root "$(abspath tests/fixtures/esp_can_receiver_v1)" \
		--build-root "$(abspath build/integration-esp-can-receiver)" \
		--transport "$(abspath build/integration-esp-can-transport/transport.json)" \
		--pass4-receipt "$(abspath build/integration-esp-can-transport/receipt.json)"

integration-esp-can-protocol-session: integration-esp-can-receiver
	@python3 ./tests/integration/run_esp_can_protocol_session.py \
		--esp-work-root "$(ESP_WORK_ROOT)" \
		--fixture-root "$(abspath tests/fixtures/esp_can_protocol_session_v1)" \
		--build-root "$(abspath build/integration-esp-can-protocol-session)"

integration-external-evidence-receipts:
	@python3 ./tests/integration/test_external_evidence_receipts.py
	@python3 ./scripts/validate_external_evidence.py \
		--evidence-root ./tests/fixtures/external_evidence_receipts/v1 \
		--observation receipts/observation.json \
		--output "$(abspath build/external-evidence-receipts/fixture.chain.receipt.json)"
	@echo "external evidence receipt contract passed"

.PHONY: integration-solver-physics
# Fresh explicit output is required; default mode fails on checking gaps.
integration-solver-physics: $(BIN)
	@test -n "$(SOLVER_PHYSICS_OUT)" || { echo "Set SOLVER_PHYSICS_OUT to a fresh output directory" >&2; exit 2; }
	@python3 tests/integration/run_solver_physics_qualification.py --compiler "$(abspath $(BIN))" --out "$(SOLVER_PHYSICS_OUT)" $(SOLVER_PHYSICS_ARGS)

integration-cli-units-metadata: $(BIN)
	@bash ./tests/integration/run_units_metadata_json.sh ./$(BIN)

integration-semantic-project-graph: $(BIN)
	@bash ./tests/integration/run_semantic_project_graph.sh ./$(BIN)

integration-physical-project-graph: $(BIN)
	@bash ./tests/integration/run_physical_project_graph.sh ./$(BIN)

integration-hardware-project-graph: $(BIN)
	@bash ./tests/integration/run_hardware_project_graph.sh ./$(BIN)

integration-x86_64-freestanding-object: $(BIN)
	@bash ./tests/integration/run_x86_64_unknown_none_freestanding.sh ./$(BIN)

dev-smoke: $(BIN)
	@mkdir -p build/examples
	@FISICS_MAX_PROCS=0 ./$(BIN) -c include/test.txt -o build/examples/include_test_smoke.o

integration: integration-cli-metadata integration-process-guard-security integration-cli-semantic-metadata integration-cli-units-metadata integration-semantic-project-graph integration-physical-project-graph integration-hardware-project-graph integration-external-evidence-receipts integration-compile-only integration-compile-link integration-x86_64-freestanding-object integration-std-atomic integration-std-atomic-link integration-compat-routing integration-overlay-units-scaffold integration-overlay-semantic-metadata integration-overlay-memory-check-contract integration-memory-check-runtime-skeleton integration-memory-check-codegen-direct-calls integration-memory-check-driver-auto-link integration-memory-check-canaries integration-memory-check-json-report integration-examples-physics-units integration-examples-semantic-metadata integration-extension-portability-macros integration-build-graph-source-json integration-build-manifest-dry-run-json integration-build-manifest-compile-db integration-build-manifest-execute

ci-guardrails: release-adapter-contract-test
	@./tests/integration/run_ci_guardrails.sh

# Final C99 behavior suite
.PHONY: final final-update final-id final-prefix final-glob final-bucket final-manifest final-memory-check final-wave final-runtime final-harness-contract-test final-probe-contract-test path-portability-contract-test final-promotion-audit final-monitored final-monitored-smoke final-timing final-timing-refresh-baseline final-timing-sync-db final-timing-rollup final-timing-sync
final: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@python3 -u tests/final/run_final.py ./$(BIN)

final-update: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@UPDATE_FINAL=1 python3 -u tests/final/run_final.py ./$(BIN)

# Exact-id slice (example: make final-id ID=14__runtime_multitu_mixed_abi_call_chain)
final-id: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@if [ -z "$(ID)" ]; then echo "ERROR: provide ID=<test_id>"; exit 2; fi
	@FINAL_FILTER="$(ID)" python3 -u tests/final/run_final.py ./$(BIN)

# Prefix slice (example: make final-prefix PREFIX=14__)
final-prefix: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@if [ -z "$(PREFIX)" ]; then echo "ERROR: provide PREFIX=<id_prefix>"; exit 2; fi
	@FINAL_PREFIX="$(PREFIX)" python3 -u tests/final/run_final.py ./$(BIN)

# Glob slice (example: make final-glob GLOB='14__runtime_multitu_*')
final-glob: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@if [ -z "$(GLOB)" ]; then echo "ERROR: provide GLOB=<fnmatch_pattern>"; exit 2; fi
	@FINAL_GLOB="$(GLOB)" python3 -u tests/final/run_final.py ./$(BIN)

# Bucket slice by metadata bucket field (example: make final-bucket BUCKET=runtime-surface)
final-bucket: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@if [ -z "$(BUCKET)" ]; then echo "ERROR: provide BUCKET=<bucket_name>"; exit 2; fi
	@FINAL_BUCKET="$(BUCKET)" python3 -u tests/final/run_final.py ./$(BIN)

# Manifest shard slice (example: make final-manifest MANIFEST=14-runtime-surface-wave43-multitu-abi-stress-promotions.json)
final-manifest: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@if [ -z "$(MANIFEST)" ]; then echo "ERROR: provide MANIFEST=<manifest_name_or_token>"; exit 2; fi
	@FINAL_MANIFEST="$(MANIFEST)" python3 -u tests/final/run_final.py ./$(BIN)

final-memory-check: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@FINAL_MANIFEST="14-runtime-surface-memory-check-overlay-runtime-contract.json" python3 -u tests/final/run_final.py ./$(BIN)

# Wave slice (runtime-focused by default).
# Examples:
#   make final-wave WAVE=43
#   make final-wave WAVE=43 WAVE_BUCKET=14-runtime-surface
WAVE_BUCKET ?= 14-runtime-surface
final-wave: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@if [ -z "$(WAVE)" ]; then echo "ERROR: provide WAVE=<number>"; exit 2; fi
	@FINAL_MANIFEST_GLOB="$(WAVE_BUCKET)-wave$(WAVE)-*.json" python3 -u tests/final/run_final.py ./$(BIN)

# Runtime convenience slice (all bucket-14 tests)
final-runtime: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@FINAL_PREFIX="14__" python3 -u tests/final/run_final.py ./$(BIN)

# Fail-closed contracts for probe execution and promotion integrity.
final-harness-contract-test:
	@python3 -u tests/final/test_run_final_contract.py

final-probe-contract-test:
	@python3 -u tests/final/probes/test_runner_contract.py
	@python3 -u tests/final/probes/test_promotion_audit_contract.py

path-portability-contract-test:
	@python3 -u tests/integration/test_path_portability.py

# Probe inventory vs promoted stable ownership audit.
final-promotion-audit: final-harness-contract-test final-probe-contract-test path-portability-contract-test
	@python3 -u tests/final/probes/run_promotion_audit.py

FINAL_TIMING_RUNS ?= 1
FINAL_TIMING_TAG ?= manual
FINAL_TIMING_LOG ?= $(abspath ../docs/private_program_docs/fisiCs/audits/make_final_timing_log.csv)
FINAL_TIMING_NOTES ?= $(abspath ../docs/private_program_docs/fisiCs/audits/make_final_timing_notes.md)
FINAL_TIMING_DB ?= $(abspath ../data/fisics_timing/make_final_timing.sqlite)
FINAL_TIMING_ROLLUP ?= $(abspath ../docs/private_program_docs/fisiCs/audits/make_final_timing_rollup.md)
FINAL_TIMING_BASELINE ?= $(abspath ../data/fisics_timing/make_final_timing_baseline.json)
FINAL_MONITORED_RUNS_ROOT ?= $(abspath build/make_final_runs)
FINAL_TIMING_NOTE ?=

# Broad full-suite checkpoint run with live status and timing history.
# Examples:
#   make final-monitored
#   make final-monitored FINAL_TIMING_TAG=checkpoint
#   make final-monitored FINAL_TIMING_RUNS=3 FINAL_TIMING_NOTE="after bucket 15 wave update"
final-monitored: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@FINAL_TIMING_RUNS="$(FINAL_TIMING_RUNS)" \
	  FINAL_TIMING_TAG="$(FINAL_TIMING_TAG)" \
	  FINAL_TIMING_LOG="$(FINAL_TIMING_LOG)" \
	  FINAL_TIMING_NOTES="$(FINAL_TIMING_NOTES)" \
	  FINAL_TIMING_NOTE="$(FINAL_TIMING_NOTE)" \
	  python3 ./scripts/run_make_final_monitored.py \
	    --baseline-json "$(FINAL_TIMING_BASELINE)" \
	    --runs-root "$(FINAL_MONITORED_RUNS_ROOT)"

final-monitored-smoke:
	@bash ./tests/integration/run_make_final_monitored_smoke.sh

# Backward-compatible timing capture alias.
# Examples:
#   make final-timing
#   make final-timing FINAL_TIMING_RUNS=3 FINAL_TIMING_TAG=checkpoint
#   make final-timing FINAL_TIMING_NOTE="after bucket 15 wave update"
final-timing: final-monitored

final-timing-refresh-baseline:
	@python3 ./scripts/refresh_make_final_timing_baseline.py \
	  --csv "$(FINAL_TIMING_LOG)" \
	  --output "$(FINAL_TIMING_BASELINE)"

# Mirror canonical CSV rows into SQLite for query/rollup use.
final-timing-sync-db:
	@./scripts/sync_make_final_timing_sqlite.py \
	  --csv "$(FINAL_TIMING_LOG)" \
	  --db "$(FINAL_TIMING_DB)"

# Render markdown rollup from SQLite.
final-timing-rollup:
	@./scripts/render_make_final_timing_rollup.py \
	  --csv "$(FINAL_TIMING_LOG)" \
	  --db "$(FINAL_TIMING_DB)" \
	  --output "$(FINAL_TIMING_ROLLUP)"

# End-to-end monitored capture + baseline refresh + sqlite mirror + markdown rollup.
final-timing-sync: final-monitored final-timing-sync-db final-timing-rollup

# === Run the compiled binary ===
run: src/Lexer/keyword_lookup.c $(BIN)
	@MallocNanoZone=0 ./$(BIN)

examples: $(BIN) examples-hello examples-canaries examples-sdl examples-physics-units examples-semantic-metadata

examples-hello: $(BIN)
	@mkdir -p $(EXAMPLES_BUILD_DIR)
	@./$(BIN) $(EXAMPLES_DIR)/hello_world.c -o $(EXAMPLES_BUILD_DIR)/hello_world
	@echo "Built $(EXAMPLES_BUILD_DIR)/hello_world"

examples-sdl: $(BIN)
	@mkdir -p $(EXAMPLES_BUILD_DIR)
	@if command -v sdl2-config >/dev/null 2>&1; then \
		./$(BIN) -c $(EXAMPLES_DIR)/sdl_window_loop.c -o $(EXAMPLES_BUILD_DIR)/sdl_window_loop.o; \
		$(CC) $(EXAMPLES_BUILD_DIR)/sdl_window_loop.o -o $(EXAMPLES_BUILD_DIR)/sdl_window_loop $$(sdl2-config --cflags --libs); \
		echo "Built $(EXAMPLES_BUILD_DIR)/sdl_window_loop"; \
	else \
		echo "Skipping SDL example build: sdl2-config not found on PATH."; \
	fi

examples-physics-units: $(BIN)
	@mkdir -p $(EXAMPLES_BUILD_DIR)
	@./$(BIN) --overlay=physics-units -Iinclude $(EXAMPLES_DIR)/physics_units/ballistics_valid.c -o $(EXAMPLES_BUILD_DIR)/ballistics_valid
	@echo "Built $(EXAMPLES_BUILD_DIR)/ballistics_valid"

examples-semantic-metadata: $(BIN)
	@bash ./examples/semantic_metadata/run_basic.sh ./$(BIN)

examples-semantic-metadata-compare: $(BIN)
	@bash ./examples/semantic_metadata/compare_compilers.sh ./$(BIN)

examples-semantic-hardware: $(BIN)
	@bash ./examples/semantic_metadata/run_hardware_project.sh "$(abspath $(BIN))" "$(abspath $(EXAMPLES_BUILD_DIR))/semantic_metadata/hardware_project"

examples-extension-portability: integration-extension-portability-macros

examples-memory-check: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@mkdir -p $(EXAMPLES_BUILD_DIR)/memory_check
	@./$(BIN) --overlay=memory-check $(EXAMPLES_DIR)/memory_check/leak_demo.c -o $(EXAMPLES_BUILD_DIR)/memory_check/leak_demo
	@./$(EXAMPLES_BUILD_DIR)/memory_check/leak_demo

examples-canaries: $(BIN)
	@mkdir -p $(EXAMPLES_BUILD_DIR)/canaries
	@./$(BIN) $(EXAMPLES_DIR)/canaries/multitu_app.c $(EXAMPLES_DIR)/canaries/multitu_lib.c -o $(EXAMPLES_BUILD_DIR)/canaries/multitu
	@./$(EXAMPLES_BUILD_DIR)/canaries/multitu
	@./$(BIN) $(EXAMPLES_DIR)/canaries/libc_string_parser.c -o $(EXAMPLES_BUILD_DIR)/canaries/libc_string_parser
	@./$(EXAMPLES_BUILD_DIR)/canaries/libc_string_parser
	@./$(BIN) $(EXAMPLES_DIR)/canaries/numeric_math.c -lm -o $(EXAMPLES_BUILD_DIR)/canaries/numeric_math
	@./$(EXAMPLES_BUILD_DIR)/canaries/numeric_math
	@echo "Built practical canaries under $(EXAMPLES_BUILD_DIR)/canaries"

examples-project: $(BIN)
	@sh $(EXAMPLES_PROJECTS_DIR)/run_project.sh run "$(EXAMPLE_PROJECT)" ./$(BIN)

examples-project-invalid: $(BIN)
	@sh $(EXAMPLES_PROJECTS_DIR)/run_project.sh invalid "$(EXAMPLE_PROJECT)" ./$(BIN) "$(EXAMPLE_CASE)"

examples-project-artifacts: $(BIN)
	@sh $(EXAMPLES_PROJECTS_DIR)/run_project.sh artifacts "$(EXAMPLE_PROJECT)" ./$(BIN)

examples-project-memory: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@sh $(EXAMPLES_PROJECTS_DIR)/run_project.sh memory "$(EXAMPLE_PROJECT)" ./$(BIN)

examples-project-video-prep: $(BIN) $(MEMCHECK_RUNTIME_LIB)
	@sh $(EXAMPLES_PROJECTS_DIR)/run_project.sh video-prep "$(EXAMPLE_PROJECT)" ./$(BIN)

union-decl: $(BIN)
	@./tests/parser/run_union_decl.sh ./$(BIN)

initializer-expr: $(BIN)
	@./tests/parser/run_initializer_expr.sh ./$(BIN)

typedef-chain: $(BIN)
	@./tests/parser/run_typedef_chain.sh ./$(BIN)

designated-init: $(BIN)
	@./tests/parser/run_designated_init.sh ./$(BIN)

control-flow: $(BIN)
	@./tests/parser/run_control_flow.sh ./$(BIN)

cast-grouped: $(BIN)
	@./tests/parser/run_cast_grouped.sh ./$(BIN)

for_typedef: $(BIN)
	@./tests/parser/run_for_typedef.sh ./$(BIN)

comma-decl-init: $(BIN)
	@./tests/parser/run_comma_decl_init.sh ./$(BIN)

function-pointer: $(BIN)
	@./tests/parser/run_function_pointer.sh ./$(BIN)

compound-literal-nested-braces: $(BIN)
	@./tests/parser/run_compound_literal_nested_braces.sh ./$(BIN)

switch-flow: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping switch_flow (codegen disabled)"
else
	@./tests/parser/run_switch_flow.sh ./$(BIN)
endif

goto-flow: $(BIN)
	@./tests/parser/run_goto_flow.sh ./$(BIN)

recovery: $(BIN)
	@./tests/parser/run_recovery.sh ./$(BIN)

pointer-arith: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping pointer-arith (codegen disabled)"
else
	@./tests/codegen/run_pointer_arith.sh ./$(BIN)
endif

codegen-pointer-deref: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-pointer-deref (codegen disabled)"
else
	@./tests/codegen/run_codegen_pointer_deref.sh ./$(BIN)
endif

codegen-pointer-diff: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-pointer-diff (codegen disabled)"
else
	@./tests/codegen/run_codegen_pointer_diff_long.sh ./$(BIN)
endif

codegen-pointer-diff-decay: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-pointer-diff-decay (codegen disabled)"
else
	@./tests/codegen/run_codegen_pointer_diff_decay.sh ./$(BIN)
endif

codegen-pointer-to-array: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-pointer-to-array (codegen disabled)"
else
	@./tests/codegen/run_codegen_pointer_to_array.sh ./$(BIN)
endif

codegen-logical-short-circuit: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-logical-short-circuit (codegen disabled)"
else
	@./tests/codegen/run_codegen_logical_short_circuit.sh ./$(BIN)
endif

codegen-function-pointer-call: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-function-pointer-call (codegen disabled)"
else
	@./tests/codegen/run_function_pointer_call.sh ./$(BIN)
endif

codegen-compound-literal-pointer-decay: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-compound-literal-pointer-decay (codegen disabled)"
else
	@./tests/codegen/run_compound_literal_pointer_decay.sh ./$(BIN)
endif

codegen-bitfield: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-bitfield (codegen disabled)"
else
	@./tests/codegen/run_codegen_bitfield.sh ./$(BIN)
endif

codegen-alignas: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-alignas (codegen disabled)"
else
	@./tests/codegen/run_codegen_alignas.sh ./$(BIN)
endif

codegen-flex-memset: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-flex-memset (codegen disabled)"
else
	@./tests/codegen/run_codegen_flex_memset.sh ./$(BIN)
endif

codegen-flex-lvalue: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-flex-lvalue (codegen disabled)"
else
	@./tests/codegen/run_codegen_flex_lvalue.sh ./$(BIN)
endif

codegen-flex-struct-array: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-flex-struct-array (codegen disabled)"
else
	@./tests/codegen/run_codegen_flex_struct_array.sh ./$(BIN)
endif

codegen-ternary-merge: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-ternary-merge (codegen disabled)"
else
	@./tests/codegen/run_codegen_ternary_merge.sh ./$(BIN)
endif

codegen-shift: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-shift (codegen disabled)"
else
	@./tests/codegen/run_codegen_shift.sh ./$(BIN)
endif

codegen-varargs-call: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-varargs-call (codegen disabled)"
else
	@./tests/codegen/run_codegen_varargs_call.sh ./$(BIN)
endif

codegen-opaque-pointer: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-opaque-pointer (codegen disabled)"
else
	@./tests/codegen/run_codegen_opaque_pointer_diag.sh ./$(BIN)
endif

codegen-const-globals: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-const-globals (codegen disabled)"
else
	@./tests/codegen/run_codegen_const_globals.sh ./$(BIN)
endif

codegen-callconv-declspec: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-callconv-declspec (codegen disabled)"
else
	@./tests/codegen/run_codegen_callconv_declspec.sh ./$(BIN)
endif

codegen-switch-dense: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-switch-dense (codegen disabled)"
else
	@./tests/codegen/run_codegen_switch_dense.sh ./$(BIN)
endif

codegen-switch-sparse: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-switch-sparse (codegen disabled)"
else
	@./tests/codegen/run_codegen_switch_sparse.sh ./$(BIN)
endif

codegen-compound-literal-storage: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-compound-literal-storage (codegen disabled)"
else
	@./tests/codegen/run_codegen_compound_literal_storage.sh ./$(BIN)
endif

codegen-builtin-expect: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-builtin-expect (codegen disabled)"
else
	@./tests/codegen/run_codegen_builtin_expect.sh ./$(BIN)
endif

codegen-weak-linkage: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping codegen-weak-linkage (codegen disabled)"
else
	@./tests/codegen/run_codegen_weak_linkage.sh ./$(BIN)
endif

statement-expr-codegen: $(BIN)
ifeq ($(DISABLE_CODEGEN),1)
	@echo "Skipping statement-expr-codegen (codegen disabled)"
else
	@./tests/codegen/run_statement_expr_codegen.sh ./$(BIN)
endif

semantic-typedef: $(BIN)
	@./tests/syntax/run_semantic_typedef.sh ./$(BIN)

semantic-initializer: $(BIN)
	@./tests/syntax/run_semantic_initializer.sh ./$(BIN)

semantic-undeclared: $(BIN)
	@./tests/syntax/run_semantic_undeclared.sh ./$(BIN)

semantic-bool: $(BIN)
	@./tests/syntax/run_semantic_bool.sh ./$(BIN)

semantic-invalid-arith: $(BIN)
	@./tests/syntax/run_semantic_invalid_arith.sh ./$(BIN)

semantic-lvalue-errors: $(BIN)
	@./tests/syntax/run_semantic_lvalue_errors.sh ./$(BIN)

semantic-pointer-errors: $(BIN)
	@./tests/syntax/run_semantic_pointer_errors.sh ./$(BIN)

semantic-pointer-qualifier: $(BIN)
	@./tests/syntax/run_semantic_pointer_qualifier.sh ./$(BIN)

semantic-function-calls: $(BIN)
	@./tests/syntax/run_semantic_function_calls.sh ./$(BIN)

semantic-tag-conflicts: $(BIN)
	@./tests/syntax/run_semantic_tag_conflicts.sh ./$(BIN)

semantic-initializer-shapes: $(BIN)
	@./tests/syntax/run_semantic_initializer_shapes.sh ./$(BIN)

semantic-flow: $(BIN)
	@./tests/syntax/run_semantic_flow.sh ./$(BIN)

semantic-goto-reachable-label: $(BIN)
	@./tests/syntax/run_semantic_goto_reachable_label.sh ./$(BIN)

semantic-switch-grouped-cases: $(BIN)
	@./tests/syntax/run_semantic_switch_grouped_cases.sh ./$(BIN)

semantic-vla-errors: $(BIN)
	@./tests/syntax/run_semantic_vla_errors.sh ./$(BIN)

semantic-vla-block: $(BIN)
	@./tests/syntax/run_semantic_vla_block.sh ./$(BIN)

semantic-struct-definition-only: $(BIN)
	@./tests/syntax/run_semantic_struct_definition_only.sh ./$(BIN)

semantic-struct-inline-declarator: $(BIN)
	@./tests/syntax/run_semantic_struct_inline_declarator.sh ./$(BIN)

semantic-anon-record-flatten: $(BIN)
	@./tests/syntax/run_semantic_anon_record_flatten.sh ./$(BIN)

semantic-vla-param-decay: $(BIN)
	@./tests/syntax/run_semantic_vla_param_decay.sh ./$(BIN)

semantic-flexible-array: $(BIN)
	@./tests/syntax/run_semantic_flexible_array.sh ./$(BIN)

semantic-knr-function: $(BIN)
	@./tests/syntax/run_semantic_knr_function.sh ./$(BIN)

semantic-unsequenced: $(BIN)
	@./tests/syntax/run_semantic_unsequenced.sh ./$(BIN)

semantic-restrict-alias: $(BIN)
	@./tests/syntax/run_semantic_restrict_alias.sh ./$(BIN)

semantic-restrict-alias-fields: $(BIN)
	@./tests/syntax/run_semantic_restrict_alias_fields.sh ./$(BIN)

semantic-alignas: $(BIN)
	@./tests/syntax/run_semantic_alignas.sh ./$(BIN)

semantic-bitfield-layout: $(BIN)
	@./tests/syntax/run_semantic_bitfield_layout.sh ./$(BIN)

semantic-long-double-layout: $(BIN)
	@./tests/syntax/run_semantic_long_double_layout.sh ./$(BIN)

semantic-atomic-qualifier: $(BIN)
	@./tests/syntax/run_semantic_atomic_qualifier.sh ./$(BIN)

semantic-static-assert-member-array-size: $(BIN)
	@./tests/syntax/run_semantic_static_assert_member_array_size.sh ./$(BIN)

semantic-static-local-float-constexpr: $(BIN)
	@./tests/syntax/run_semantic_static_local_float_constexpr.sh ./$(BIN)

semantic-static-float-constexpr: $(BIN)
	@./tests/syntax/run_static_float_constexpr.sh ./$(BIN)

semantic-flexible-array-layout: $(BIN)
	@./tests/syntax/run_semantic_flexible_array_layout.sh ./$(BIN)

semantic-union-anon-member: $(BIN)
	@./tests/syntax/run_semantic_union_anon_member.sh ./$(BIN)

semantic-sizeof-alignof-vla: $(BIN)
	@./tests/syntax/run_sizeof_alignof_vla.sh ./$(BIN)

semantic-case-non-ice: $(BIN)
	@./tests/syntax/run_case_non_ice.sh ./$(BIN)

semantic-char-escape-consteval: $(BIN)
	@./tests/syntax/run_char_escape_consteval.sh ./$(BIN)

semantic-ternary-merge-ptr: $(BIN)
	@./tests/syntax/run_ternary_merge_ptr.sh ./$(BIN)

semantic-shift-unsigned: $(BIN)
	@./tests/syntax/run_shift_unsigned.sh ./$(BIN)

compound-literal-lvalues: $(BIN)
	@./tests/syntax/run_compound_literal_lvalues.sh ./$(BIN)

semantic-complex-declarators: $(BIN)
	@./tests/syntax/run_semantic_complex_declarators.sh ./$(BIN)

statement-expr-enabled: $(BIN)
	@./tests/parser/run_statement_expr_enabled.sh ./$(BIN)

statement-expr-default: $(BIN)
	@./tests/parser/run_statement_expr_default.sh ./$(BIN)

statement-expr-disabled: $(BIN)
	@./tests/parser/run_statement_expr_disabled.sh ./$(BIN)

parser-expression-depth: $(BIN)
	@./tests/parser/run_expression_depth.sh ./$(BIN)

spec-tests: $(BIN)
	@./tests/spec/test_run_ast_golden_contract.sh ./$(BIN)
	@MallocNanoZone=0 DISABLE_CODEGEN=1 ./tests/spec/run_ast_golden.sh ./$(BIN)

parser-tests: union-decl initializer-expr typedef-chain designated-init control-flow \
              cast-grouped for_typedef comma-decl-init function-pointer \
              compound-literal-nested-braces switch-flow goto-flow \
              statement-expr-enabled statement-expr-default statement-expr-disabled \
              parser-expression-depth recovery

syntax-tests: semantic-typedef semantic-initializer semantic-undeclared semantic-bool \
              semantic-invalid-arith semantic-lvalue-errors semantic-pointer-errors \
              semantic-pointer-qualifier semantic-function-calls semantic-tag-conflicts \
              semantic-initializer-shapes semantic-flow semantic-goto-reachable-label \
              semantic-switch-grouped-cases \
              semantic-vla-errors semantic-vla-block \
              semantic-struct-definition-only semantic-struct-inline-declarator \
	              semantic-vla-param-decay semantic-flexible-array \
	              semantic-knr-function semantic-unsequenced semantic-restrict-alias \
	              semantic-restrict-alias-fields \
	              semantic-alignas semantic-bitfield-layout semantic-long-double-layout \
	              semantic-atomic-qualifier \
	              semantic-static-assert-member-array-size \
	              semantic-static-local-float-constexpr \
	              semantic-static-float-constexpr \
	              semantic-flexible-array-layout semantic-union-anon-member \
	              semantic-anon-record-flatten \
	              semantic-sizeof-alignof-vla \
	              semantic-case-non-ice semantic-char-escape-consteval \
              semantic-ternary-merge-ptr semantic-shift-unsigned \
              compound-literal-lvalues \
              semantic-complex-declarators

codegen-tests: pointer-arith codegen-pointer-deref codegen-pointer-diff codegen-pointer-diff-decay \
               codegen-pointer-to-array codegen-logical-short-circuit \
               codegen-function-pointer-call codegen-compound-literal-pointer-decay \
               codegen-bitfield codegen-alignas codegen-flex-memset codegen-flex-lvalue \
               codegen-flex-struct-array \
               codegen-ternary-merge codegen-shift codegen-varargs-call \
               codegen-callconv-declspec codegen-switch-dense codegen-switch-sparse \
               codegen-opaque-pointer codegen-const-globals \
               codegen-compound-literal-storage codegen-builtin-expect codegen-weak-linkage \
               statement-expr-codegen

test-binary-smoke: $(BIN)
	@BINARY_LEVEL=smoke python3 tests/binary/run_binary.py ./$(BIN)

test-binary-io: $(BIN)
	@BINARY_LEVEL=io python3 tests/binary/run_binary.py ./$(BIN)

test-binary-link: $(BIN)
	@BINARY_LEVEL=link python3 tests/binary/run_binary.py ./$(BIN)

test-binary-sdl: $(BIN)
	@BINARY_LEVEL=sdl python3 tests/binary/run_binary.py ./$(BIN)

test-binary-stdio: $(BIN)
	@BINARY_LEVEL=stdio python3 tests/binary/run_binary.py ./$(BIN)

test-binary-math: $(BIN)
	@BINARY_LEVEL=math python3 tests/binary/run_binary.py ./$(BIN)

test-binary-fortify: $(BIN)
	@BINARY_LEVEL=fortify python3 tests/binary/run_binary.py ./$(BIN)

test-binary-abi: $(BIN)
	@BINARY_LEVEL=abi python3 tests/binary/run_binary.py ./$(BIN)

test-binary-corpus: $(BIN)
	@BINARY_LEVEL=corpus python3 tests/binary/run_binary.py ./$(BIN)

test-binary-header: $(BIN)
	@BINARY_LEVEL=header python3 tests/binary/run_binary.py ./$(BIN)

test-binary-header-shadow: shim-build-shadow
	@SYSTEM_INCLUDE_PATHS="$(SYS_SHIMS_OVERLAY):$(SYS_SHIMS_INCLUDE)" \
		BINARY_LEVEL=header python3 tests/binary/run_binary.py ./fisics_shim_shadow

test-binary-diff: $(BIN)
	@BINARY_LEVEL=diff python3 tests/binary/run_binary.py ./$(BIN)

test-binary-wave: $(BIN)
	@if [ -z "$(WAVE)" ]; then echo "ERROR: provide WAVE=<n>"; exit 2; fi
	@if [ -n "$(BINARY_WAVE_BUCKET)" ]; then \
		BINARY_MANIFEST="$(BINARY_WAVE_BUCKET)-wave$(WAVE).json" python3 tests/binary/run_binary.py ./$(BIN); \
	else \
		BINARY_MANIFEST="wave$(WAVE).json" python3 tests/binary/run_binary.py ./$(BIN); \
	fi

.PHONY: test-binary-timeout-output
test-binary-timeout-output:
	@python3 tests/binary/test_timeout_output.py

test-binary: test-binary-timeout-output test-binary-smoke test-binary-io test-binary-link test-binary-sdl test-binary-stdio test-binary-math test-binary-fortify test-binary-abi test-binary-corpus test-binary-header test-binary-diff

test-binary-id: $(BIN)
	@if [ -z "$(ID)" ]; then echo "ERROR: provide ID=<test_id>"; exit 2; fi
	@BINARY_FILTER="$(ID)" python3 tests/binary/run_binary.py ./$(BIN)

binary-regen: $(BIN)
	@if [ -z "$(TEST)" ]; then echo "ERROR: provide TEST=<test_id>"; exit 2; fi
	@if [ "$(CONFIRM)" != "YES" ]; then echo "ERROR: set CONFIRM=YES"; exit 2; fi
	@UPDATE_BINARY=1 BINARY_FILTER="$(TEST)" python3 tests/binary/run_binary.py ./$(BIN)

test: frontend-analysis-leak-test frontend-lifetime-test physical-coverage-contract-test physical-affine-contract-test physical-semantics-contract-test physical-policy-contract-test spec-tests parser-tests syntax-tests codegen-tests preprocessor-tests integration-cli-metadata integration-process-guard-security integration-cli-semantic-metadata integration-cli-units-metadata integration-semantic-project-graph integration-physical-project-graph integration-hardware-project-graph integration-external-evidence-receipts integration-x86_64-freestanding-object integration-diags-pack integration-diags-json-metadata integration-direct-diag-json-metadata integration-include-stack-diag-json integration-macro-trace-diag-json integration-diagnostic-explain-cli integration-units-diag-json-details integration-units-return-contracts integration-units-access-contracts integration-units-sqrt-contracts integration-units-math-contracts integration-units-frame-local-contracts integration-units-frame-boundary-contracts integration-units-frame-recovery-contracts integration-std-atomic integration-std-atomic-link integration-compat-routing integration-overlay-units-scaffold integration-overlay-semantic-metadata integration-overlay-memory-check-contract integration-memory-check-runtime-skeleton integration-memory-check-codegen-direct-calls integration-memory-check-driver-auto-link integration-memory-check-canaries integration-memory-check-json-report integration-examples-physics-units integration-examples-semantic-metadata integration-extension-portability-macros integration-build-graph-source-json integration-build-manifest-dry-run-json integration-build-manifest-compile-db integration-build-manifest-execute build-manifest-contract-test
preprocessor-tests: $(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_stringify_paste.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_variadic.sh ./$(BIN)
	@MallocNanoZone=0 FISICS_TEST_SHARED_ROOT="$(abspath $(SHARED_ROOT))" ./tests/preprocessor/run_pp_expr.sh
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_if.sh
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_ifdef_keyword.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_nested.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_include_stringize.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_include_basic.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_include_search.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_include_next.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_include_pragma_once.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_preserve.sh ./$(BIN)
	@MallocNanoZone=0 ./tests/preprocessor/run_pp_deps.sh ./$(BIN)
	@./tests/preprocessor/run_pp_macro_adjacent.sh ./$(BIN)
	@./tests/preprocessor/run_pp_builtins.sh ./$(BIN)
	@./tests/preprocessor/run_pp_trigraph_digraph.sh ./$(BIN)
	@./tests/preprocessor/run_pp_macro_recursion.sh ./$(BIN)
	@./tests/preprocessor/run_pp_recursive_guard.sh ./$(BIN)
	@./tests/preprocessor/run_pp_macro_depth.sh ./$(BIN)
	@./tests/preprocessor/run_pp_system_include.sh ./$(BIN)
	@./tests/preprocessor/run_pp_external_system_include.sh ./$(BIN)
	@./tests/preprocessor/run_pp_cli_define_string_macro.sh ./$(BIN)
	@./tests/preprocessor/run_pp_cli_define_string_macro_escaped.sh ./$(BIN)
	@./tests/preprocessor/run_pp_float_limits_macro.sh ./$(BIN)
	@./tests/preprocessor/run_pp_builtin_more.sh ./$(BIN)
	@./tests/preprocessor/run_pp_pragma_stdc.sh ./$(BIN)

shim-build-shadow:
	@$(MAKE) SHIM_MODE=shadow all

shim-parse-smoke: shim-build-shadow
	@echo "Running shim parse smoke with $(BIN) (SHIM_MODE=shadow)..."
	@SYSTEM_INCLUDE_PATHS="$(SYS_SHIMS_OVERLAY):$${SYSTEM_INCLUDE_PATHS:-}" \
		./tests/preprocessor/run_pp_system_include.sh ./fisics_shim_shadow
	@SYSTEM_INCLUDE_PATHS="$(SYS_SHIMS_OVERLAY):$${SYSTEM_INCLUDE_PATHS:-}" \
		./tests/preprocessor/run_pp_include_search.sh ./fisics_shim_shadow

shim-parse-parity:
	@echo "Building baseline compiler..."
	@$(MAKE) SHIM_MODE=off all
	@echo "Building shim-shadow compiler..."
	@$(MAKE) SHIM_MODE=shadow all
	@echo "Comparing baseline vs shim-shadow system include behavior..."
	@./tests/preprocessor/run_pp_system_include.sh ./fisics
	@SYSTEM_INCLUDE_PATHS="$(SYS_SHIMS_OVERLAY):$${SYSTEM_INCLUDE_PATHS:-}" \
		./tests/preprocessor/run_pp_system_include.sh ./fisics_shim_shadow
	@./tests/preprocessor/run_pp_include_search.sh ./fisics
	@SYSTEM_INCLUDE_PATHS="$(SYS_SHIMS_OVERLAY):$${SYSTEM_INCLUDE_PATHS:-}" \
		./tests/preprocessor/run_pp_include_search.sh ./fisics_shim_shadow
	@echo "shim parity checks passed (baseline and shadow paths both valid)."

shim-parse-parity-quiet:
	@echo "Building baseline compiler..."
	@$(MAKE) SHIM_MODE=off all
	@echo "Building shim-shadow compiler..."
	@$(MAKE) SHIM_MODE=shadow all
	@./tests/preprocessor/run_pp_shim_quiet_parity.sh ./fisics ./fisics_shim_shadow "$(SYS_SHIMS_OVERLAY)" "$(SYS_SHIMS_INCLUDE)"

shim-language-profile:
	@echo "Building baseline compiler..."
	@$(MAKE) SHIM_MODE=off all
	@echo "Building shim-shadow compiler..."
	@$(MAKE) SHIM_MODE=shadow all
	@./tests/preprocessor/run_pp_shim_language_profile.sh ./fisics ./fisics_shim_shadow "$(SYS_SHIMS_OVERLAY)" "$(SYS_SHIMS_INCLUDE)" "$(SHIM_PROFILE_ID)" "$(SHIM_PROFILE_VERSION)"

shim-language-profile-negative:
	@echo "Building shim-shadow compiler..."
	@$(MAKE) SHIM_MODE=shadow all
	@./tests/preprocessor/run_pp_shim_language_profile_negative.sh ./fisics_shim_shadow "$(SYS_SHIMS_OVERLAY)" "$(SYS_SHIMS_INCLUDE)" "$(SHIM_PROFILE_ID)" "$(SHIM_PROFILE_VERSION)"

shim-s6-gate:
	@$(MAKE) shim-language-profile
	@$(MAKE) shim-language-profile-negative
	@echo "fisiCs S6 shim profile gate passed."

shim-gate:
	@$(MAKE) shim-parse-parity-quiet
	@$(MAKE) -C $(SYS_SHIMS_DIR) conformance
	@echo "fisiCs shim gate passed."

FRONTEND_TEST_SRCS := $(wildcard tests/unit/frontend_api*.c)
FRONTEND_TEST_BINS := $(patsubst tests/unit/%.c,$(BUILD_DIR)/tests/%,$(FRONTEND_TEST_SRCS))
FRONTEND_CONTRACT_TEST_SRCS := $(wildcard tests/unit/frontend_api_contract_*.c)
FRONTEND_CONTRACT_TEST_BINS := $(patsubst tests/unit/%.c,$(BUILD_DIR)/tests/%,$(FRONTEND_CONTRACT_TEST_SRCS))
BUILD_MANIFEST_CONTRACT_TEST := $(BUILD_DIR)/tests/build_manifest_contract

# Count the macro snapshot handed to each public analysis. The linked compiler
# and its ordinary destructor still perform all allocation and cleanup.
$(BUILD_DIR)/tests/lifetime_macro_table.o: src/Preprocessor/macro_table.c
	@mkdir -p "$(@D)"
	$(CC) $(CFLAGS) $(INCLUDES) -Dmacro_table_clone=lifetime_table_clone \
	    -Dmacro_table_destroy=lifetime_table_destroy -MMD -MP -c $< -o $@

-include $(BUILD_DIR)/tests/lifetime_macro_table.d

$(BUILD_DIR)/tests/frontend_api_contract_diagnostic_lifetime: tests/unit/frontend_api_contract_diagnostic_lifetime.c $(BUILD_DIR)/tests/lifetime_macro_table.o $(LIB_FRONTEND)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@ $(LDFLAGS) -pthread

$(BUILD_DIR)/tests/%: tests/unit/%.c $(LIB_FRONTEND)
	@mkdir -p $(BUILD_DIR)/tests
	$(CC) $(CFLAGS) $(INCLUDES) $< "$(LIB_FRONTEND)" -o $@ $(LDFLAGS)

# Use the native allocation census where available. Every platform runs the
# same 32 successful calls and checks the caller-owned result contract.
.PHONY: frontend-analysis-leak-test
frontend-analysis-leak-test: $(BUILD_DIR)/tests/frontend_analysis_leak_census
	@set -e; for fixture in "" pointer; do \
	    "$<" $$fixture >/dev/null; \
	    if [ "$$(uname -s)" = Darwin ]; then \
	        report=$$(mktemp); \
	        leaks -quiet -atExit -- "$<" $$fixture >"$$report" 2>&1 && \
	            grep -E ': 0 leaks for 0 total leaked bytes' "$$report" || \
	            { cat "$$report"; rm -f "$$report"; exit 1; }; \
	        rm -f "$$report"; \
	    fi; \
	done

$(BUILD_DIR)/tests/frontend_analysis_leak_census: LDFLAGS += -pthread

.PHONY: frontend-lifetime-test
frontend-lifetime-test: $(BUILD_DIR)/tests/frontend_api_contract_diagnostic_lifetime
	@$< >/dev/null
	@echo "Frontend diagnostic lifetime contract: PASS"

# Interleave two public calls at the real units pointer-read lookup.
$(BUILD_DIR)/tests/isolation_expr_walk.o: src/Extensions/Units/units_expr_semantics.c
	@mkdir -p "$(@D)"
	$(CC) $(CFLAGS) $(INCLUDES) -Dfisics_units_record_access_result=isolation_record_access_result -MMD -MP -c $< -o $@

-include $(BUILD_DIR)/tests/isolation_expr_walk.d

$(BUILD_DIR)/tests/frontend_units_isolation: tests/unit/frontend_units_isolation.c $(BUILD_DIR)/tests/isolation_expr_walk.o $(LIB_FRONTEND)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@ $(LDFLAGS) -pthread

.PHONY: frontend-units-isolation-test
frontend-units-isolation-test: $(BUILD_DIR)/tests/frontend_units_isolation
	@python3 tests/integration/run_frontend_units_isolation.py "$<"

test frontend-contract-test frontend-api-test: frontend-units-isolation-test

frontend-api-test: $(LIB_FRONTEND) $(FRONTEND_TEST_BINS)
	@echo "Running frontend API tests..."
	@for t in $(FRONTEND_TEST_BINS); do \
		out=$$(mktemp); \
		if ! $$t >$$out 2>&1; then \
			echo "FAIL $$t"; \
			cat $$out; \
			rm -f $$out; \
			exit 1; \
		fi; \
		rm -f $$out; \
	done; \
	echo "Frontend API tests: PASS"

frontend-contract-test: $(LIB_FRONTEND) $(FRONTEND_CONTRACT_TEST_BINS)
	@echo "Running frontend contract bucket tests..."
	@for t in $(FRONTEND_CONTRACT_TEST_BINS); do \
		out=$$(mktemp); \
		if ! $$t >$$out 2>&1; then \
			echo "FAIL $$t"; \
			cat $$out; \
			rm -f $$out; \
			exit 1; \
		fi; \
		rm -f $$out; \
	done; \
	echo "Frontend contract bucket: PASS"

build-manifest-contract-test: $(BUILD_MANIFEST_CONTRACT_TEST)
	@$(BUILD_MANIFEST_CONTRACT_TEST)
	@echo "Build manifest contract test: PASS"

HARNESS_SRC := tests/harness/frontend_harness.c
HARNESS_BIN := $(BUILD_DIR)/tests/frontend_harness

$(HARNESS_BIN): $(HARNESS_SRC) $(LIB_FRONTEND)
	@mkdir -p $(BUILD_DIR)/tests
	$(CC) $(CFLAGS) $(INCLUDES) $(HARNESS_SRC) "$(LIB_FRONTEND)" -o $@ $(LDFLAGS)

frontend-harness: $(HARNESS_BIN)
	@$(HARNESS_BIN)

REAL_PROJECTS_STAGE_A_RUNNER := tests/real_projects/runners/run_project_compile_tests.py
REAL_PROJECTS_STAGE_B_RUNNER := tests/real_projects/runners/run_project_link_subset_tests.py
REAL_PROJECTS_STAGE_C_RUNNER := tests/real_projects/runners/run_project_full_build_tests.py
REAL_PROJECTS_STAGE_D_RUNNER := tests/real_projects/runners/run_project_runtime_smoke_tests.py
REAL_PROJECTS_STAGE_E_RUNNER := tests/real_projects/runners/run_project_golden_behavior_tests.py
REAL_PROJECTS_STAGE_F_RUNNER := tests/real_projects/runners/run_project_perf_telemetry_tests.py
OS_POLICY_RUNNER := tests/os_policy/run_os_policy.py
REAL_PROJECT ?= datalab
REAL_PROJECT_RUNS ?= 5

realproj-stage-a:
	@python3 $(REAL_PROJECTS_STAGE_A_RUNNER) --project $(REAL_PROJECT)

realproj-stage-a-self:
	@python3 $(REAL_PROJECTS_STAGE_A_RUNNER) --project fisiCs

realproj-stage-a-repeat:
	@i=1; \
	while [ $$i -le $(REAL_PROJECT_RUNS) ]; do \
		echo "realproj-stage-a repeat $$i/$(REAL_PROJECT_RUNS) (project=$(REAL_PROJECT))"; \
		python3 $(REAL_PROJECTS_STAGE_A_RUNNER) --project $(REAL_PROJECT) || exit $$?; \
		i=$$((i + 1)); \
	done

realproj-stage-b:
	@python3 $(REAL_PROJECTS_STAGE_B_RUNNER) --project $(REAL_PROJECT)

realproj-stage-c:
	@python3 $(REAL_PROJECTS_STAGE_C_RUNNER) --project $(REAL_PROJECT)

realproj-stage-d:
	@python3 $(REAL_PROJECTS_STAGE_D_RUNNER) --project $(REAL_PROJECT)

realproj-stage-e:
	@python3 $(REAL_PROJECTS_STAGE_E_RUNNER) --project $(REAL_PROJECT)

realproj-stage-f:
	@python3 $(REAL_PROJECTS_STAGE_F_RUNNER) --project $(REAL_PROJECT)

os-policy-object: $(BIN)
	@python3 $(OS_POLICY_RUNNER) --tier object

os-policy-runtime: $(BIN)
	@python3 $(OS_POLICY_RUNNER) --tier runtime

os-policy-guest: $(BIN)
	@python3 $(OS_POLICY_RUNNER) --tier guest

os-policy-contract: $(BIN)
	@python3 tests/os_policy/test_runner_contract.py
	@python3 tests/os_policy/test_external_canary_contract.py

os-policy: $(BIN) os-policy-contract
	@python3 $(OS_POLICY_RUNNER) --tier all --continue-on-failure

tests: test frontend-api-test

# === Phony Targets ===
.PHONY: all clean run dev-smoke examples examples-hello examples-sdl examples-physics-units examples-semantic-metadata examples-semantic-metadata-compare examples-semantic-hardware examples-extension-portability examples-canaries examples-project examples-project-invalid examples-project-artifacts examples-project-memory examples-project-video-prep integration-esp-can-topology integration-esp-can-simulation integration-esp-can-transport integration-esp-can-receiver integration-esp-can-protocol-session \
        release-clean release-contract release-adapter-contract-test release-build-clean release-build release-stage release-manifest release-archive release-archive-zip release-archive-tgz \
        release-manifest-from-stage release-archive-zip-from-stage release-archive-tgz-from-stage \
        release-sign release-notarize release-verify release-verify-authenticated release-pkg release-all \
        release-bridge-prepare release-bridge-verify release-bridge \
        union-decl initializer-expr typedef-chain designated-init control-flow \
        cast-grouped for_typedef function-pointer pointer-arith switch-flow \
        goto-flow semantic-typedef semantic-initializer semantic-undeclared \
        semantic-bool semantic-invalid-arith semantic-lvalue-errors semantic-pointer-errors \
        semantic-pointer-qualifier semantic-function-calls semantic-tag-conflicts \
        semantic-initializer-shapes semantic-flow semantic-struct-definition-only \
        semantic-vla-param-decay codegen-pointer-deref codegen-pointer-diff \
        codegen-pointer-to-array codegen-logical-short-circuit \
        compound-literal-lvalues \
        codegen-function-pointer-call codegen-compound-literal-pointer-decay \
        codegen-bitfield \
        statement-expr-enabled statement-expr-default statement-expr-disabled recovery preprocessor-tests frontend-harness \
        frontend-contract-test build-manifest-contract-test \
        statement-expr-codegen codegen-bitfield semantic-anon-record-flatten \
        parser-tests syntax-tests codegen-tests spec-tests test tests semantic-alignas codegen-flex-lvalue codegen-flex-struct-array \
        semantic-static-assert-member-array-size semantic-static-local-float-constexpr \
        test-binary test-binary-smoke test-binary-io test-binary-link test-binary-sdl test-binary-stdio test-binary-math test-binary-fortify test-binary-abi test-binary-corpus test-binary-header test-binary-header-shadow test-binary-diff test-binary-wave test-binary-id binary-regen \
        integration-cli-metadata integration-process-guard-security integration-cli-semantic-metadata integration-esp-portable-c-contract integration-esp-portable-c integration-esp-semantic-physical-contract integration-esp-semantic-physical integration-esp-hardware-compatibility-contract integration-esp-hardware-compatibility integration-esp-deterministic-proof-contract integration-esp-deterministic-proof integration-esp-realization-evidence-contract integration-esp-realization-evidence integration-external-evidence-receipts integration-cli-units-metadata integration-semantic-project-graph integration-physical-project-graph integration-hardware-project-graph integration-diags-pack integration-diags-json-metadata integration-direct-diag-json-metadata integration-include-stack-diag-json integration-macro-trace-diag-json integration-diagnostic-explain-cli integration-units-diag-json-details integration-units-return-contracts integration-units-access-contracts integration-units-sqrt-contracts integration-units-math-contracts integration-units-frame-local-contracts integration-units-frame-boundary-contracts integration-units-frame-recovery-contracts integration-x86_64-freestanding-object integration-std-atomic integration-std-atomic-link integration-compat-routing integration-overlay-units-scaffold integration-overlay-semantic-metadata integration-overlay-memory-check-contract integration-memory-check-runtime-skeleton integration-memory-check-codegen-direct-calls integration-memory-check-driver-auto-link integration-memory-check-canaries integration-memory-check-json-report memory-check-test integration-examples-physics-units integration-examples-semantic-metadata integration-extension-portability-macros integration-build-graph-source-json integration-build-manifest-dry-run-json integration-build-manifest-compile-db integration-build-manifest-execute ci-guardrails \
        runtime-memory-check runtime-clean examples-memory-check \
        realproj-stage-a realproj-stage-a-self realproj-stage-a-repeat realproj-stage-b realproj-stage-c realproj-stage-d realproj-stage-e realproj-stage-f \
        os-policy-contract os-policy-object os-policy-runtime os-policy-guest os-policy \
        shim-build-shadow shim-parse-smoke shim-parse-parity shim-parse-parity-quiet shim-language-profile shim-language-profile-negative shim-s6-gate shim-gate

# Portable validation of the monitored-run history boundary.
test-final-monitor-contract:
	@python3 -B scripts/test_run_make_final_monitored.py
.PHONY: test-final-monitor-contract

# Hardware-free compiler/declaration/projection gate; no external ESP execution.
test-esp-aht20-binding-contract: $(BIN)
	@FISICS_TEST_COMPILER="$(abspath $(BIN))" python3 -B tests/integration/test_esp_aht20_binding.py
.PHONY: test-esp-aht20-binding-contract

test: test-attachment-handoff test-final-monitor-contract test-esp-aht20-binding-contract

# Private CLI ledger index: independent ordering oracle and allocation failures.
.PHONY: cross-tu-index-test
cross-tu-index-test: $(BUILD_DIR)/tests/main_cross_tu_index_contract
	@$(BUILD_DIR)/tests/main_cross_tu_index_contract

test: cross-tu-index-test

.PHONY: integration-cross-tu-ledger
integration-cross-tu-ledger: $(BIN)
	@python3 -B tests/integration/run_cross_tu_ledger_contract.py --compiler "$(abspath $(BIN))"

test: integration-cross-tu-ledger

.PHONY: integration-units-declarator-contracts
integration-units-declarator-contracts: $(BIN)
	@out=$$(mktemp -d); rmdir "$$out"; \
	python3 -B tests/integration/run_units_declarator_contracts.py --compiler "$(abspath $(BIN))" --out "$$out"; \
	status=$$?; if [ $$status -eq 0 ]; then rm -rf "$$out"; else echo "Retained failed declarator contracts: $$out"; fi; exit $$status

test: integration-units-declarator-contracts

.PHONY: units-coverage-contract-test
units-coverage-contract-test: $(BUILD_DIR)/tests/frontend_api_contract_units_coverage
	@$(BUILD_DIR)/tests/frontend_api_contract_units_coverage

.PHONY: integration-units-coverage-contracts
integration-units-coverage-contracts: $(BIN)
	@out=$$(mktemp -d); rmdir "$$out"; \
	python3 -B tests/integration/run_units_coverage_contracts.py --compiler "$(abspath $(BIN))" --out "$$out"; \
	status=$$?; if [ $$status -eq 0 ]; then rm -rf "$$out"; else echo "Retained failed coverage contracts: $$out"; fi; exit $$status

test: integration-units-coverage-contracts

.PHONY: integration-units-coverage-strict-contracts
integration-units-coverage-strict-contracts: $(BIN)
	@out=$$(mktemp -d); rmdir "$$out"; \
	python3 -B tests/integration/run_units_coverage_strict_contracts.py --compiler "$(abspath $(BIN))" --out "$$out"; \
	status=$$?; if [ $$status -eq 0 ]; then rm -rf "$$out"; else echo "Retained failed strict coverage contracts: $$out"; fi; exit $$status

test: integration-units-coverage-strict-contracts

.PHONY: integration-units-coverage-acceptance
integration-units-coverage-acceptance: $(BIN)
	@out=$$(mktemp -d); rmdir "$$out"; \
	python3 -B tests/integration/run_units_coverage_acceptance.py --compiler "$(abspath $(BIN))" --out "$$out"; \
	status=$$?; if [ $$status -eq 0 ]; then rm -rf "$$out"; else echo "Retained failed P3 acceptance: $$out"; fi; exit $$status

test: integration-units-coverage-acceptance

.PHONY: integration-units-storage-contracts
integration-units-storage-contracts: $(BIN)
	@out=$$(mktemp -d); rmdir "$$out"; \
	python3 -B tests/integration/run_units_storage_contracts.py --compiler "$(abspath $(BIN))" --out "$$out"; \
	status=$$?; if [ $$status -eq 0 ]; then rm -rf "$$out"; else echo "Retained failed storage contracts: $$out"; fi; exit $$status

test: integration-units-storage-contracts

# External actual-source qualification: explicit owner root and fresh output only.
.PHONY: integration-units-structural-source-contracts
integration-units-structural-source-contracts: $(BIN)
	@test -n "$(STRUCTURAL_SOURCE_ROOT)" -a -n "$(STRUCTURAL_SOURCE_OUT)"
	python3 tests/integration/run_units_structural_source_contracts.py --compiler $(BIN) --source-root "$(STRUCTURAL_SOURCE_ROOT)" --base-root "$(STRUCTURAL_BASE_ROOT)" --out "$(STRUCTURAL_SOURCE_OUT)"

# Standalone physical catalog/policy model (no source overlay enabled by this gate).
.PHONY: physical-policy-contract-test
physical-policy-contract-test: $(BUILD_DIR)/tests/physical_policy_loader
	@python3 tests/integration/run_physical_policy_contracts.py --probe $(BUILD_DIR)/tests/physical_policy_loader

.PHONY: physical-semantics-contract-test
physical-semantics-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_semantics_contract
	@$(BUILD_DIR)/tests/physical_semantics_contract tests/fixtures/physical_semantics/policy.json
	@python3 tests/integration/run_physical_semantics_contracts.py --compiler $(abspath $(BIN))

.PHONY: physical-affine-contract-test
physical-affine-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_affine_contract
	@$(BUILD_DIR)/tests/physical_affine_contract tests/fixtures/physical_semantics/policy.json
	@python3 tests/integration/run_physical_affine_contracts.py --compiler $(abspath $(BIN))

.PHONY: physical-coverage-contract-test
physical-coverage-contract-test: $(BIN)
	@python3 tests/integration/run_physical_coverage_contracts.py --compiler $(abspath $(BIN))

# Bounded actual-source physical acceptance; external owner remains read-only.
.PHONY: integration-physical-solver-acceptance
integration-physical-solver-acceptance: $(BIN)
	@test -n "$(STRUCTURAL_SOURCE_ROOT)" -a -n "$(STRUCTURAL_BASE_ROOT)" -a -n "$(PHYSICAL_SOLVER_OUT)"
	@mkdir "$(PHYSICAL_SOLVER_OUT)"
	python3 tests/integration/run_units_structural_source_contracts.py --physical --compiler $(BIN) --source-root "$(STRUCTURAL_SOURCE_ROOT)" --base-root "$(STRUCTURAL_BASE_ROOT)" --out "$(PHYSICAL_SOLVER_OUT)/structural"
	python3 tests/integration/run_physical_solver_acceptance.py --compiler $(BIN) --structural-output "$(PHYSICAL_SOLVER_OUT)/structural" --base-root "$(STRUCTURAL_BASE_ROOT)" --out "$(PHYSICAL_SOLVER_OUT)/acceptance"

.PHONY: physical-operation-contract-test
physical-operation-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@python3 tests/integration/run_physical_operation_contracts.py --compiler $(BIN) --probe $(BUILD_DIR)/tests/physical_operations_contract

test: physical-operation-contract-test

.PHONY: physical-scalar-contract-test
physical-scalar-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@python3 tests/integration/run_physical_scalar_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_operations_contract)

test: physical-scalar-contract-test

.PHONY: physical-mechanical-contract-test
physical-mechanical-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_mechanical_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_operations_contract)

test: physical-mechanical-contract-test

# Joined actual-source mechanical acceptance; costs remain an explicit serial step.
.PHONY: integration-mechanical-solver-acceptance
integration-mechanical-solver-acceptance: $(BIN)
	@test -n "$(STRUCTURAL_SOURCE_ROOT)" -a -n "$(STRUCTURAL_BASE_ROOT)" -a -n "$(PHYSICAL_SOLVER_OUT)"
	@mkdir "$(PHYSICAL_SOLVER_OUT)"
	PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_units_structural_source_contracts.py --mechanical --compiler $(abspath $(BIN)) --source-root "$(STRUCTURAL_SOURCE_ROOT)" --base-root "$(STRUCTURAL_BASE_ROOT)" --out "$(PHYSICAL_SOLVER_OUT)/structural"
	PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_solver_acceptance.py --mechanical --compiler $(abspath $(BIN)) --structural-output "$(PHYSICAL_SOLVER_OUT)/structural" --base-root "$(STRUCTURAL_BASE_ROOT)" --out "$(PHYSICAL_SOLVER_OUT)/acceptance"

.PHONY: physical-representation-contract-test
physical-representation-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_representations_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_representation_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_representations_contract)

test: physical-representation-contract-test

.PHONY: integration-representation-solver-acceptance
integration-representation-solver-acceptance: $(BIN)
	@test -n "$(MATH_SOURCE_ROOT)" -a -n "$(STRUCTURAL_SOURCE_ROOT)" -a -n "$(REPRESENTATION_SOLVER_OUT)"
	PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_representation_pilots.py --compiler $(abspath $(BIN)) --math-root "$(MATH_SOURCE_ROOT)" --structural-root "$(STRUCTURAL_SOURCE_ROOT)" --out "$(REPRESENTATION_SOLVER_OUT)"

.PHONY: physical-frame-contract-test
physical-frame-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_frames_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_frame_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_frames_contract)

test: physical-frame-contract-test

.PHONY: physical-frame-flow-contract-test
physical-frame-flow-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_frame_flow_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_frame_flow_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_frame_flow_contract)

test: physical-frame-flow-contract-test

.PHONY: physical-rotation-contract-test
physical-rotation-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_frame_flow_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_rotation_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_frame_flow_contract)

test: physical-rotation-contract-test

.PHONY: physical-frame-completion-contract-test
physical-frame-completion-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_frame_flow_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_frame_completion_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_frame_flow_contract)

test: physical-frame-completion-contract-test

.PHONY: aggregate-hfa-contract-test
aggregate-hfa-contract-test: $(BIN)
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_aggregate_hfa_contracts.py --compiler $(abspath $(BIN))

test: aggregate-hfa-contract-test

.PHONY: physical-energy-contract-test
physical-energy-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_energy_contract $(BUILD_DIR)/tests/physical_frame_flow_contract
	@PYTHONDONTWRITEBYTECODE=1 python3 tests/integration/run_physical_energy_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_energy_contract) --flow-probe $(abspath $(BUILD_DIR)/tests/physical_frame_flow_contract)

test: physical-energy-contract-test

# Bounded compiler-only thermal prerequisite qualification; no solver adoption.
.PHONY: physical-thermal-contract-test
physical-thermal-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@python3 -B tests/integration/run_physical_thermal_contracts.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_operations_contract)

test: physical-thermal-contract-test

# External numerical owners are explicit; this gate is not part of make test.
.PHONY: integration-thermal-owner-acceptance
integration-thermal-owner-acceptance: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@test -n "$(THERMAL_CORE_ROOT)" -a -n "$(THERMAL_HOST_ROOT)" -a -n "$(THERMAL_BASELINE_CORE)" -a -n "$(THERMAL_BASELINE_BIN)" -a -n "$(THERMAL_PHYSICS_ROOT)" -a -n "$(THERMAL_ACCEPTANCE_OUT)" || (echo "Set all THERMAL owner, frozen baseline, PhysicsSim and fresh output variables; see docs/physical_thermal_contracts.md"; exit 2)
	@python3 -B tests/integration/run_thermal_owner_acceptance.py --compiler $(abspath $(BIN)) --probe $(abspath $(BUILD_DIR)/tests/physical_operations_contract) --core-root "$(THERMAL_CORE_ROOT)" --host-root "$(THERMAL_HOST_ROOT)" --baseline-core "$(THERMAL_BASELINE_CORE)" --baseline-bin "$(THERMAL_BASELINE_BIN)" --physics-root "$(THERMAL_PHYSICS_ROOT)" --out "$(THERMAL_ACCEPTANCE_OUT)"

.PHONY: physical-cosmic-contract-test
physical-cosmic-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@root=$$(mktemp -d "$${TMPDIR:-/tmp}/fisics-cosmic.XXXXXX"); python3 -B tests/integration/run_physical_cosmic_contracts.py --compiler "$(abspath $(BIN))" --probe "$(abspath $(BUILD_DIR)/tests/physical_operations_contract)" --out "$$root/results"; code=$$?; if [ $$code -eq 0 ]; then rm -rf "$$root"; else echo "Failed Cosmic contract evidence: $$root"; fi; exit $$code

test: physical-cosmic-contract-test

.PHONY: physical-cosmic-math-contract-test
physical-cosmic-math-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@root=$$(mktemp -d "$${TMPDIR:-/tmp}/fisics-cosmic-math.XXXXXX"); python3 -B tests/integration/run_physical_cosmic_math_contracts.py --compiler "$(abspath $(BIN))" --probe "$(abspath $(BUILD_DIR)/tests/physical_operations_contract)" --out "$$root/results"; code=$$?; if [ $$code -eq 0 ]; then rm -rf "$$root"; else echo "Failed Cosmic math evidence: $$root"; fi; exit $$code
test: physical-cosmic-math-contract-test

# Pair/adaptive encounter scalar model extends the planar policy explicitly.
.PHONY: physical-cosmic-encounter-contract-test
physical-cosmic-encounter-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@root=$$(mktemp -d "$${TMPDIR:-/tmp}/fisics-cosmic-encounter.XXXXXX"); python3 -B tests/integration/run_physical_cosmic_math_contracts.py --fixture cosmic_encounter --compiler "$(abspath $(BIN))" --probe "$(abspath $(BUILD_DIR)/tests/physical_operations_contract)" --out "$$root/results"; code=$$?; if [ $$code -eq 0 ]; then rm -rf "$$root"; else echo "Failed Cosmic encounter evidence: $$root"; fi; exit $$code
test: physical-cosmic-encounter-contract-test

.PHONY: physical-cosmic-spatial-contract-test
physical-cosmic-spatial-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@root=$$(mktemp -d "$${TMPDIR:-/tmp}/fisics-cosmic-spatial.XXXXXX"); python3 -B tests/integration/run_physical_cosmic_spatial_contracts.py --compiler "$(abspath $(BIN))" --probe "$(abspath $(BUILD_DIR)/tests/physical_operations_contract)" --out "$$root/results"; code=$$?; if [ $$code -eq 0 ]; then rm -rf "$$root"; else echo "Failed Cosmic spatial evidence: $$root"; fi; exit $$code
test: physical-cosmic-spatial-contract-test

.PHONY: physical-cosmic-population-contract-test
physical-cosmic-population-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@root=$$(mktemp -d "$${TMPDIR:-/tmp}/fisics-cosmic-population.XXXXXX"); python3 -B tests/integration/run_physical_cosmic_math_contracts.py --fixture cosmic_population --compiler "$(abspath $(BIN))" --probe "$(abspath $(BUILD_DIR)/tests/physical_operations_contract)" --out "$$root/results"; code=$$?; if [ $$code -eq 0 ]; then rm -rf "$$root"; else echo "Failed Cosmic population evidence: $$root"; fi; exit $$code
test: physical-cosmic-population-contract-test

.PHONY: physical-cosmic-interaction-contract-test
physical-cosmic-interaction-contract-test: $(BIN) $(BUILD_DIR)/tests/physical_operations_contract
	@root=$$(mktemp -d "$${TMPDIR:-/tmp}/fisics-cosmic-interaction.XXXXXX"); python3 -B tests/integration/run_physical_cosmic_math_contracts.py --fixture cosmic_interaction --compiler "$(abspath $(BIN))" --probe "$(abspath $(BUILD_DIR)/tests/physical_operations_contract)" --out "$$root/results"; code=$$?; if [ $$code -eq 0 ]; then rm -rf "$$root"; else echo "Failed Cosmic interaction evidence: $$root"; fi; exit $$code
test: physical-cosmic-interaction-contract-test

.PHONY: integration-electrothermal-contracts
integration-electrothermal-contracts:
	@test -n "$(THERMAL_PHYSICS_ROOT)" -a -n "$(ELECTROTHERMAL_COMPILER)" -a -n "$(THERMAL_CORE_ROOT)" -a -n "$(THERMAL_HOST_ROOT)" -a -n "$(ELECTROTHERMAL_ESP_ROOT)" -a -n "$(ELECTROTHERMAL_NATIVE)" -a -n "$(ELECTROTHERMAL_NATIVE_IDENTITY)" -a -n "$(ELECTROTHERMAL_LEGACY_NATIVE)" -a -n "$(ELECTROTHERMAL_OUT)" || (echo "Set explicit ELECTROTHERMAL tool/owner/output variables; see docs/physical_thermal_contracts.md"; exit 2)
	@python3 -B tests/integration/run_electrothermal_boundary_contracts.py --compiler "$(ELECTROTHERMAL_COMPILER)" --core-root "$(THERMAL_CORE_ROOT)" --host-root "$(THERMAL_HOST_ROOT)" --esp-root "$(ELECTROTHERMAL_ESP_ROOT)" --native "$(ELECTROTHERMAL_NATIVE)" --native-identity "$(ELECTROTHERMAL_NATIVE_IDENTITY)" --legacy-native "$(ELECTROTHERMAL_LEGACY_NATIVE)" --physics-root "$(THERMAL_PHYSICS_ROOT)" --out "$(ELECTROTHERMAL_OUT)"

# Final joined boundary qualification is opt-in and never part of make test.
.PHONY: integration-electrothermal-acceptance
integration-electrothermal-acceptance:
	@test -n "$(ELECTROTHERMAL_COMPILER)" -a -n "$(THERMAL_CORE_ROOT)" -a -n "$(THERMAL_HOST_ROOT)" -a -n "$(ELECTROTHERMAL_ESP_ROOT)" -a -n "$(THERMAL_PHYSICS_ROOT)" -a -n "$(THERMAL_BASELINE_CORE)" -a -n "$(THERMAL_BASELINE_BIN)" -a -n "$(ELECTROTHERMAL_LEGACY_NATIVE)" -a -n "$(ELECTROTHERMAL_ACCEPTANCE_OUT)" -a -n "$(ELECTROTHERMAL_ACCEPTANCE_SCRATCH)" || (echo "Set explicit tools, owners, baseline and fresh ELECTROTHERMAL_ACCEPTANCE_OUT/SCRATCH; see docs/physical_thermal_contracts.md"; exit 2)
	@python3 -B tests/integration/run_electrothermal_acceptance.py --compiler "$(ELECTROTHERMAL_COMPILER)" --core-root "$(THERMAL_CORE_ROOT)" --host-root "$(THERMAL_HOST_ROOT)" --esp-root "$(ELECTROTHERMAL_ESP_ROOT)" --physics-root "$(THERMAL_PHYSICS_ROOT)" --baseline-core "$(THERMAL_BASELINE_CORE)" --baseline-bin "$(THERMAL_BASELINE_BIN)" --legacy-native "$(ELECTROTHERMAL_LEGACY_NATIVE)" --out "$(ELECTROTHERMAL_ACCEPTANCE_OUT)" --scratch "$(ELECTROTHERMAL_ACCEPTANCE_SCRATCH)"

# Explicit opt-in; no default compiler or solver adoption.
.PHONY: integration-thermostructural-source
integration-thermostructural-source: $(BIN)
	@test -n "$(THERMOSTRUCTURAL_CORE_ROOT)" -a -n "$(THERMOSTRUCTURAL_OUT)" || (echo 'Set THERMOSTRUCTURAL_CORE_ROOT and fresh THERMOSTRUCTURAL_OUT' >&2; exit 2)
	python3 -B tests/integration/run_thermostructural_source_contracts.py --compiler "$(abspath $(BIN))" --core-root "$(THERMOSTRUCTURAL_CORE_ROOT)" --out "$(THERMOSTRUCTURAL_OUT)"

.PHONY: integration-physical-storage-snapshots
integration-physical-storage-snapshots: $(BIN)
	@out=$$(mktemp -d); \
	if python3 -B tests/integration/run_physical_storage_snapshots.py --compiler "$(abspath $(BIN))" --out "$$out/results"; then \
	  rm -rf "$$out"; \
	else echo "Storage snapshot failure evidence retained: $$out"; exit 1; fi

.PHONY: physical-mutable-storage-contract-test
physical-mutable-storage-contract-test: $(BIN)
	@mkdir -p "$(BUILD_DIR)"
	@out=$$(mktemp -d "$(BUILD_DIR)/physical-mutable-storage.XXXXXX"); \
	if python3 -B tests/integration/run_physical_mutable_storage.py --compiler "$(abspath $(BIN))" --out "$$out/check"; then \
	  cp "$$out/check/results.json" "$(BUILD_DIR)/physical-mutable-storage-results.json"; \
	  rm -rf "$$out"; \
	else echo "Mutable storage failure evidence retained at $$out"; exit 1; fi
test: physical-mutable-storage-contract-test

preparation-producer-contract-test:
	@python3 -B tests/integration/test_preparation_producer.py

.PHONY: preparation-producer-contract-test

endif # ordinary compiler graph
