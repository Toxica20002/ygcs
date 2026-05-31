# ygcs — Unified C++ Google Cloud Storage (GCS) Emulator & Client

`ygcs` is a high-performance Google Cloud Storage (GCS) emulator solution entirely written in **C++**, featuring both an **Emulator Server** (port of Go's `fake-gcs-server` powered by the Drogon HTTP framework) and a **Unified CLI / TUI Client** (built on FTXUI).

The repository implements a clean architecture layered design (Entities, Repositories, Use Cases, Controllers/Presenters) ensuring superb scalability, low memory footprint, and high execution speed.

---

## 🚀 Key Features

### 1. Emulator Server (`ygcs`)
* Tightly compatible with Google Cloud Storage JSON API v1 specification.
* **Bucket Management**: Creates, lists, retrieves details (get/info), patches configurations, and deletes buckets.
* **Object Management**: Supports uploading, downloading, metadata reading and patching, absolute deletion, composing, and copying/renaming objects (`rewrite`/`copy`).
* **Robust Upload Operations**:
  * Simple Upload (Direct content post).
  * Multipart Upload (Metadata + raw binary streams).
  * Resumable Upload (Stateful chunk-by-chunk uploads utilizing an upload ID)—ideal for larger datasets.
* In-memory storage by default, resulting in ultra-fast setups perfect for integration testing and local CI/CD pipelines.

### 2. Client TUI / CLI (`ygcs-cli`)
* **Interactive TUI Mode**: Visually driven console dashboard utilizing FTXUI to let developers walk through folders, browse structures, inspect parameters, and manage objects without memorizing syntaxes.
* **Full-featured CLI Mode**: Comprehensive command-line dispatcher for scripted operations (project status, seed scripts, folder/bucket/object management).

---

## 📂 Project Structure

```
.
├── CMakeLists.txt              # Standard root build configuration
├── config/                     # Configuration blueprints (config.json, config.yaml)
├── src/                        # Main application logic folder
│   ├── CMakeLists.txt
│   ├── server/                 # --- EMULATOR SERVER ---
│   │   ├── main.cc             # Drogon HTTP server initialization
│   │   ├── AppContext.h        # Dependency injection context (Core components wire-up)
│   │   ├── core/               # Entities & interface descriptors (e.g. IStorageRepository.h)
│   │   ├── services/           # Business-logic layer / Use Cases (Bucket, Object, Uploads)
│   │   ├── repositories/       # Infrastructure implementations (e.g. MemoryStorageRepository.h)
│   │   ├── controllers/        # REST controllers (Endpoints matching Google API standards)
│   │   └── adapters/           # JSON presenters formatting Google-compatible payloads
│   └── cli/                    # --- TUI / CLI CLIENT ---
│       ├── main.cc             # CLI entrypoint routing requests to interactive TUI or dispatchers
│       ├── commands/           # CLI implementations (list, upload, script execution, etc.)
│       ├── http/               # HTTP client utility to communicate with the Emulator
│       └── tui/                # Terminal interactive graphical UI components (FTXUI)
├── tests/                      # Testing codebase (Unit tests & Emulator integration checks)
└── uploads/                    # Physical temporary runtime uploads cache
```

---

## 🛠️ System Prerequisites

To build and run this emulator ecosystem, ensure your machine satisfies:

* **OS**: Linux or macOS
* **C++ Compiler**: A compiler supporting **C++17** or above (GCC 9+ or Clang 10+ recommended).
* **CMake**: Minimum version `3.5`.
* **System-installed dependencies**:
  * **Drogon Framework** (High-efficiency networking framework).
  * **OpenSSL** (Cryptographical helpers).
  * **JsonCpp** (JSON serialization support).
* *Note*: The **FTXUI** visual framework is fetched and assembled automatically on-the-fly via CMake's `FetchContent` capabilities—no manual package installation is required.

---

## 🏗️ Installation & Compilation

Execute the following standard build routine inside your shell:

### Step 1: Create a build workspace directory
```bash
mkdir -p build
cd build
```

### Step 2: Configure the project with CMake
```bash
cmake ..
```

### Step 3: Compile targets
```bash
make -j$(nproc)
```
*(On macOS platforms, replace `$(nproc)` with `sysctl -n hw.ncpu`)*

Upon successful compilation, three main binaries are produced inside the `build/` directory:
1. `build/src/server/ygcs` (or `build/ygcs` depending on the build setup): The GCS Emulator Service.
2. `build/src/cli/ygcs-cli` (or `build/ygcs-cli`): The CLI/TUI visual client.
3. `build/tests/ygcs_test` (or `build/ygcs_test`): Automated logic verification tests.

---

## 🚦 Usage Walkthrough

### 1. Launching the Emulator Service (`ygcs`)

The emulator binds to `0.0.0.0` on port `4443` over `http` by default. Command:

```bash
# Run from repository root
./build/ygcs
# Or directly from build subdirectory
./build/src/server/ygcs
```

It can also be parameterized dynamically through command-line flags or environment state overrides:

| Flag | Equivalent Env Variable | Description | Default Metric |
| :--- | :--- | :--- | :--- |
| `-scheme` | `FAKE_GCS_SCHEME` | Networking protocol | `http` |
| `-host` | `FAKE_GCS_HOST` | Bound IP address | `0.0.0.0` |
| `-port` | `FAKE_GCS_PORT` | Listening channel | `4443` |
| `-location` | `FAKE_GCS_LOCATION` | Default region for brand-new buckets | `US-CENTRAL1` |

Custom configuration launch example:
```bash
./build/ygcs -host 127.0.0.1 -port 9000 -location ASIA-EAST1
```

---

### 2. Engaging the Client CLI & TUI (`ygcs-cli`)

`ygcs-cli` reads connectivity credentials automatically from terminal flags or from existing state (`FAKE_GCS_HOST`, `FAKE_GCS_PORT`, `GOOGLE_CLOUD_PROJECT`).

#### A. Interactive UI Mode (TUI)
Walk through GCS structure interactively within the console by typing:
```bash
./build/ygcs-cli
# Or explicitly invoke
./build/ygcs-cli tui
```
*Allows selecting buckets, scrolling contents, reading object metadata, and viewing sizes with intuitive arrow/tab keys.*

#### B. Direct Commands Mode (CLI)
Perform headless routines or run quick commands:

```bash
# Display full usage manual and help
./build/ygcs-cli --help

# Show emulator configuration current settings
./build/ygcs-cli config show

# Fetch project instance active statuses
./build/ygcs-cli status project

# Create a brand-new storage bucket
./build/ygcs-cli create bucket my-bucket-abc

# Initialize multiple buckets in batch
./build/ygcs-cli create buckets bucket-1 bucket-2 bucket-3

# Enumerate all existing repositories
./build/ygcs-cli list buckets

# Upload a local file payload onto remote bucket location
./build/ygcs-cli upload object my-bucket-abc /path/to/local/file.txt folders/remote_file.txt

# List objects with standard hierarchy and specific prefixes
./build/ygcs-cli list objects my-bucket-abc --prefix folders/

# Fetch and download remote objects down to disk
./build/ygcs-cli download object my-bucket-abc folders/remote_file.txt --out /tmp/download_dir/

# Delete an existing object permanently
./build/ygcs-cli delete object my-bucket-abc folders/remote_file.txt

# Run scripted executions for automated data seeding
./build/ygcs-cli run script seed.txt
```

*Note: `seed.txt` is standard text file grouping multiple GCS client CLI action rows to execute consecutively.*

---

### 3. Running Automated Tests

Run integration and service logic unit assertions with:

```bash
./build/tests/ygcs_test
```

This runs 37 test cases executing 100 assertions, checking things like `MemoryStorageRepository` operations, `BucketUseCases`, `ObjectUseCases`, and file upload mechanics.

---

## 🎯 SDK Integration (External Google Cloud SDKs)

To connect third-party apps (e.g. applications in Python, Go, Node.js, Java using official Google Cloud client libraries) to this local emulator, wire them up using environment overrides:

```bash
export STORAGE_EMULATOR_HOST=http://localhost:4443
export GOOGLE_CLOUD_PROJECT=local-emulator
```

The GCS library client will automatically route all transactions transparently to our mock environment instead of GCP production endpoints.
