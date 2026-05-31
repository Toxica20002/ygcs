#pragma once

#include <string>
#include <fstream>

namespace cli
{

    /// Configuration for connecting to the GCS emulator.
    struct Config
    {
        std::string host = "localhost";
        int port = 4443;
        std::string project = "local-emulator";
    };

    /// Represents an HTTP response.
    struct Response
    {
        int status = 0;
        std::string body;

        /// Checks if the response returns a successful HTTP status code (2xx).
        bool ok() const { return status >= 200 && status < 300; }
    };

    /// A socket wrapper that provides buffered read operations.
    struct BufferedSocket
    {
        int fd = -1;
        std::string buf;

        /// Read a CRLF-terminated line (strips \r\n).
        bool readLine(std::string &line);

        /// Read exactly n bytes, write directly to file.
        bool readNToFile(size_t n, std::ofstream &ofs);

        /// Read exactly n bytes, append to string.
        bool readN(size_t n, std::string &out);

        /// Read all remaining data on socket and write to file.
        void drainToFile(std::ofstream &ofs);

        /// Read all remaining data on socket and append to string.
        void drainTo(std::string &out);
    };

    /// Establish a TCP connection to the specified host and port.
    int tcpConnect(const std::string &host, int port);

    /// Send all data over the given file descriptor robustly.
    bool sendAll(int fd, const char *data, size_t len);

    /// Parse an HTTP response from the buffered socket.
    Response parseResponse(BufferedSocket &bs, const std::string *outFile);

    /// Perform a generic HTTP request.
    Response doRequest(const std::string &host, int port,
                       const std::string &method, const std::string &path,
                       const std::string &body = "",
                       const std::string &ct = "",
                       const std::string *outFile = nullptr);

    /// Perform a POST request upload of a local file.
    Response postFilePath(const std::string &host, int port,
                          const std::string &path, const std::string &filePath,
                          const std::string &ct = "application/octet-stream");

    /// HTTP GET request wrapper helper.
    Response httpGet(const Config &c, const std::string &path, const std::string *outFile = nullptr);

    /// HTTP POST request wrapper helper.
    Response httpPost(const Config &c, const std::string &path, const std::string &body = "",
                      const std::string &ct = "application/json");

    /// HTTP DELETE request wrapper helper.
    Response httpDelete(const Config &c, const std::string &path);

} // namespace cli
