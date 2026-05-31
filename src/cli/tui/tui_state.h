#pragma once

#include "../http/http_client.h"
#include <string>
#include <vector>

namespace cli
{

    /// Manages the state, input variables, and operations of the Terminal User Interface.
    struct TuiState
    {
        Config config;
        std::string statusMsg = "Welcome! Use Tab to navigate and Escape to quit.";
        bool isErrorStatus = false;

        // Tab navigation
        int selectedTab = 0;
        std::vector<std::string> tabNames = {" 🪣  Buckets", " 📦  Objects", " ⚙️  Config", " ❓  Help"};

        // Buckets list
        std::vector<std::string> bucketNames;
        std::vector<std::string> bucketDisplayNames;
        int selectedBucketIdx = 0;
        std::string newBucketInput = "";

        // Objects list
        std::string currentBucketName = ""; // The active bucket we are listing
        struct ObjectInfo
        {
            std::string name;
            std::string size;
            std::string updated;
        };
        std::vector<ObjectInfo> objects;
        std::vector<std::string> objectDisplayNames;
        int selectedObjectIdx = 0;
        std::string prefixInput = "";
        std::string uploadLocalPathInput = "";
        std::string uploadDestPathInput = "";
        std::string downloadOutputDirInput = ".";
        std::string newFolderNameInput = "";

        // Config inputs
        std::string hostInput = "";
        std::string portInput = "";
        std::string projectInput = "";
        std::string serverHealth = "Checking...";
        bool isHealthy = false;

        /// Checks server connection health and updates health status variables.
        void checkHealth();

        /// Refreshes the list of buckets in the active project.
        void refreshBuckets();

        /// Refreshes the list of objects in the selected bucket.
        void refreshObjects();

        /// Transitions to the Objects tab to list objects in the currently selected bucket.
        void exploreSelectedBucket();

        /// Triggers HTTP request to delete the selected bucket.
        void deleteSelectedBucket();

        /// Clears/deletes all buckets in the server.
        void clearAllBuckets();

        /// Creates a new bucket using the name placed in newBucketInput.
        void createBucket();

        /// Deletes the selected object in the current bucket.
        void deleteSelectedObject();

        /// Downloads the selected object into downloadOutputDirInput.
        void downloadSelectedObject();

        /// Uploads a local file to the selected destination path.
        void uploadObject();

        /// Creates a new folder inside the current bucket.
        void createFolder();

        /// Applies configuration fields from inputs and rechecks health.
        void applyConfig();
    };

} // namespace cli
