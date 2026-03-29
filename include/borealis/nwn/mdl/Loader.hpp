/*
 * This file is part of Borealis MDL Library.
 * Copyright (C) 2020-2026 Varenx
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

/**
 * @file Loader.hpp
 * @brief MDL model loading functionality.
 *
 * This file defines the MdlLoader class which handles loading MDL models
 * from files or memory, including automatic supermodel resolution and
 * dependency tracking for lazy loading from archives.
 */

#include <filesystem>
#include <span>
#include <unordered_set>
#include "Model.hpp"
#include "Types.hpp"

namespace borealis::nwn::mdl
{

    /**
     * @brief Result of loading a model from memory with dependency tracking.
     *
     * Can represent three states:
     * - Success: model is loaded and ready to use
     * - Needs more data: dependencies are missing (listed in missingModels)
     * - Failed: a parse or format error occurred
     */
    struct LoadFromMemoryResult
    {
        std::optional<Model> model; ///< Loaded model (if successful).
        std::vector<std::string> missingModels; ///< Missing dependency names (lowercase).
        std::optional<Error> error; ///< Error details (if failed).

        /**
         * @brief Check if loading succeeded.
         * @return True if model is loaded and ready.
         */
        [[nodiscard]] auto success() const -> bool
        {
            return model.has_value();
        }

        /**
         * @brief Check if more data is needed.
         * @return True if dependencies are missing.
         */
        [[nodiscard]] auto needsMoreData() const -> bool
        {
            return !missingModels.empty();
        }

        /**
         * @brief Check if loading failed with an error.
         * @return True if an error occurred.
         */
        [[nodiscard]] auto failed() const -> bool
        {
            return error.has_value();
        }

        /**
         * @brief Convert to Result<Model>.
         *
         * Converts this result to a standard Result type. Missing dependencies
         * are converted to an error message.
         *
         * @return Result containing the model or an error.
         */
        auto toResult() && -> Result<Model>
        {
            if (model)
            {
                return std::move(*model);
            }
            if (error)
            {
                return std::unexpected(*error);
            }
            if (!missingModels.empty())
            {
                std::string msg = "Missing dependencies: ";
                for (size_t i = 0; i < missingModels.size(); ++i)
                {
                    if (i > 0)
                        msg += ", ";
                    msg += missingModels[i];
                }
                return std::unexpected(Error(msg));
            }
            return std::unexpected(Error("Unknown error"));
        }
    };

    /**
     * @brief MDL model loader.
     *
     * Handles loading models from files or memory buffers. Supports both
     * binary and ASCII MDL formats, automatic supermodel resolution,
     * and lazy loading with dependency tracking.
     *
     * @note Instances are not thread-safe. Create separate loaders per thread.
     */
    class MdlLoader
    {
    public:
        /// @name Dependency Resolution
        /// Methods for determining what resources are needed before loading.
        /// @{

        /**
         * @brief Get the supermodel name from raw model data.
         *
         * Performs a quick parse of the model header without loading the
         * full model. Useful for building dependency chains.
         *
         * @param data Raw model file data.
         * @return Supermodel name, or empty string if none or "NULL".
         */
        static auto getSupermodelName(std::span<const std::byte> data) -> Result<std::string>;

        /**
         * @brief Get all missing dependencies for a model.
         *
         * Recursively checks the supermodel chain and returns names of
         * models that are not present in the provided data map.
         * Results are ordered with the most ancestral supermodel first.
         *
         * @param modelName Name of the model to check (lowercase).
         * @param rawModels Map of available model data.
         * @return List of missing model names in load order.
         */
        static auto getMissingDependencies(std::string_view modelName,
                                           const ModelDataMap& rawModels)
            -> Result<std::vector<std::string>>;

        /// @}

        /// @name Filesystem Loading
        /// Methods for loading models from files.
        /// @{

        /**
         * @brief Load a model from file with supermodel resolution.
         *
         * Loads the model and recursively loads and merges any supermodels
         * from the same directory.
         *
         * @param path Path to the MDL file.
         * @return Loaded model or error.
         */
        auto loadFromFile(const std::filesystem::path& path) -> Result<Model>;

        /**
         * @brief Load a single model file without supermodel resolution.
         *
         * Loads only the specified model without attempting to load
         * or merge any supermodels.
         *
         * @param path Path to the MDL file.
         * @return Loaded model or error.
         */
        static auto loadSingleFromFile(const std::filesystem::path& path) -> Result<Model>;

        /// @}

        /// @name Memory Loading
        /// Methods for loading models from raw data buffers.
        /// @{

        /**
         * @brief Load a model from memory with dependency tracking.
         *
         * Attempts to load the model and its supermodels from the provided
         * data map. If dependencies are missing, returns them in the result
         * so the caller can load them and retry.
         *
         * @param modelName Name of the model to load (lowercase, key in rawModels).
         * @param rawModels Map of model name to raw data.
         * @return Result with model, missing dependencies, or error.
         */
        auto loadFromMemoryWithDeps(std::string_view modelName, const ModelDataMap& rawModels)
            -> LoadFromMemoryResult;

        /**
         * @brief Load a model from memory.
         *
         * Loads the model and merges supermodels from the provided data map.
         * All required supermodels must be present or loading will fail.
         *
         * @param modelName Name of the model to load (lowercase).
         * @param rawModels Map containing the model and all its supermodels.
         * @return Loaded model or error.
         */
        auto loadFromMemory(std::string_view modelName, const ModelDataMap& rawModels)
            -> Result<Model>;

        /**
         * @brief Load a single model from raw data.
         *
         * Loads only the model data without supermodel resolution.
         *
         * @param data Raw model file data.
         * @return Loaded model or error.
         */
        static auto loadSingle(std::span<const std::byte> data) -> Result<Model>;

        /// @}

        /// @name Format Detection
        /// @{

        /**
         * @brief Check if data is in binary MDL format.
         *
         * Binary format is identified by having zero as the first 4 bytes.
         *
         * @param data Raw model file data.
         * @return True if binary format, false if ASCII.
         */
        static auto isBinaryFormat(std::span<const std::byte> data) -> bool;

        /// @}

    private:
        static auto readFile(const std::filesystem::path& path) -> std::vector<std::byte>;

        static auto parseData(std::span<const std::byte> data,
                              const std::filesystem::path& resourcePath) -> Result<Model>;

        void loadAndMergeSupermodels(Model& model, const std::filesystem::path& resourcePath,
                                     std::unordered_set<std::string>& loadedModels);

        void loadAndMergeSupermodelsFromMemory(Model& model, const ModelDataMap& rawModels,
                                               std::unordered_set<std::string>& loadedModels);

        void mergeSupermodel(Model& derived, Model& supermodel);

        void mergeNodeTrees(const std::unique_ptr<Node>& derivedRoot,
                            const std::unique_ptr<Node>& superRoot);

        static void mergePartNumbers(Node* derivedNode,
                                     std::unordered_map<std::string, Node*>& superNodes);

        static void buildNodeMap(Node* node, std::unordered_map<std::string, Node*>& nodeMap);

        auto cloneNode(const Node* source) -> std::unique_ptr<Node>;

        void mergeMissingNodes(Node* derivedNode, Node* superNode,
                               std::unordered_map<std::string, Node*>& derivedNodes);
    };

} // namespace borealis::nwn::mdl
