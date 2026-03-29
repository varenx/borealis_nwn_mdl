BUILD_DIR := build_docs

.PHONY: docs reformat

docs:
	cmake -S . -B $(BUILD_DIR) -DBOREALIS_NWN_MDL_BUILD_DOCS=ON
	cmake --build $(BUILD_DIR) --target borealis_nwn_mdl_docs
	@echo "Documentation generated at: $(BUILD_DIR)/docs/html/index.html"

reformat:
	find src include -type f \( -name '*.cpp' -o -name '*.hpp' \) -exec clang-format -i {} +
