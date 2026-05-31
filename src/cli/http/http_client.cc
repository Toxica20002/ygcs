#include "http_client.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <sstream>
#include <map>

namespace cli
{

    // ─────────────────────────────────────────────────────────────────────────────
    // BufferedSocket Implementation
    // ─────────────────────────────────────────────────────────────────────────────

    bool BufferedSocket::readLine(std::string &line)
    {
        for (;;)
        {
            auto pos = buf.find("\r\n");
            if (pos != std::string::npos)
            {
                line = buf.substr(0, pos);
                buf.erase(0, pos + 2);
                return true;
            }
            char tmp[4096];
            ssize_t r = recv(fd, tmp, sizeof(tmp), 0);
            if (r <= 0)
            {
                auto lf = buf.find('\n');
                if (lf != std::string::npos)
                {
                    const size_t end = (lf > 0 && buf[lf - 1] == '\r') ? lf - 1 : lf;
                    line = buf.substr(0, end);
                    buf.erase(0, lf + 1);
                    return true;
                }
                if (!buf.empty())
                {
                    line = buf;
                    buf.clear();
                    return true;
                }
                return false;
            }
            buf.append(tmp, static_cast<size_t>(r));
        }
    }

    bool BufferedSocket::readNToFile(size_t n, std::ofstream &ofs)
    {
        const size_t from_buf = std::min(n, buf.size());
        ofs.write(buf.data(), static_cast<std::streamsize>(from_buf));
        buf.erase(0, from_buf);
        size_t remaining = n - from_buf;
        while (remaining > 0)
        {
            char tmp[8192];
            ssize_t r = recv(fd, tmp, std::min(sizeof(tmp), remaining), 0);
            if (r <= 0)
            {
                return false;
            }
            ofs.write(tmp, r);
            remaining -= static_cast<size_t>(r);
        }
        return true;
    }

    bool BufferedSocket::readN(size_t n, std::string &out)
    {
        while (buf.size() < n)
        {
            char tmp[8192];
            const size_t want = std::min(sizeof(tmp), n - buf.size());
            ssize_t r = recv(fd, tmp, want, 0);
            if (r <= 0)
            {
                out.append(buf);
                buf.clear();
                return false;
            }
            buf.append(tmp, static_cast<size_t>(r));
        }
        out.append(buf.data(), n);
        buf.erase(0, n);
        return true;
    }

    void BufferedSocket::drainToFile(std::ofstream &ofs)
    {
        ofs.write(buf.data(), static_cast<std::streamsize>(buf.size()));
        buf.clear();
        char tmp[8192];
        ssize_t r;
        while ((r = recv(fd, tmp, sizeof(tmp), 0)) > 0)
        {
            ofs.write(tmp, r);
        }
    }

    void BufferedSocket::drainTo(std::string &out)
    {
        out.append(buf);
        buf.clear();
        char tmp[8192];
        ssize_t r;
        while ((r = recv(fd, tmp, sizeof(tmp), 0)) > 0)
        {
            out.append(tmp, static_cast<size_t>(r));
        }
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Socket helper functions
    // ─────────────────────────────────────────────────────────────────────────────

    int tcpConnect(const std::string &host, int port)
    {
        struct addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        struct addrinfo *res = nullptr;
        if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0)
        {
            return -1;
        }
        int fd = -1;
        for (auto *rp = res; rp; rp = rp->ai_next)
        {
            fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
            if (fd < 0)
            {
                continue;
            }
            if (connect(fd, rp->ai_addr, rp->ai_addrlen) == 0)
            {
                break;
            }
            close(fd);
            fd = -1;
        }
        freeaddrinfo(res);
        return fd;
    }

    bool sendAll(int fd, const char *data, size_t len)
    {
        while (len > 0)
        {
            ssize_t n = send(fd, data, len, MSG_NOSIGNAL);
            if (n <= 0)
            {
                return false;
            }
            data += n;
            len -= static_cast<size_t>(n);
        }
        return true;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // HTTP Response Parsing & Requests
    // ─────────────────────────────────────────────────────────────────────────────

    Response parseResponse(BufferedSocket &bs, const std::string *outFile)
    {
        Response r;
        std::string line;
        if (!bs.readLine(line))
        {
            r.status = -1;
            r.body = "no response";
            return r;
        }
        {
            std::istringstream ss(line);
            std::string ver;
            if (!(ss >> ver >> r.status))
            {
                r.status = -1;
                r.body = "bad status line";
                return r;
            }
        }

        std::map<std::string, std::string> hdrs;
        while (bs.readLine(line) && !line.empty())
        {
            auto pos = line.find(':');
            if (pos == std::string::npos)
            {
                continue;
            }
            std::string key = line.substr(0, pos);
            std::string val = line.substr(pos + 1);
            std::transform(key.begin(), key.end(), key.begin(), ::tolower);
            const auto s = val.find_first_not_of(" \t");
            hdrs[key] = (s != std::string::npos) ? val.substr(s) : "";
        }

        const bool toFile = outFile && !outFile->empty() && r.ok();
        std::ofstream ofs;
        if (toFile)
        {
            ofs.open(*outFile, std::ios::binary);
            if (!ofs.is_open())
            {
                r.status = -1;
                r.body = "Cannot open: " + *outFile;
                return r;
            }
        }

        const bool chunked = hdrs["transfer-encoding"].find("chunked") != std::string::npos;
        if (chunked)
        {
            for (;;)
            {
                std::string szLine;
                if (!bs.readLine(szLine))
                {
                    break;
                }
                auto semi = szLine.find(';');
                if (semi != std::string::npos)
                {
                    szLine = szLine.substr(0, semi);
                }
                if (szLine.empty())
                {
                    break;
                }
                size_t chunkSz = 0;
                try
                {
                    chunkSz = std::stoul(szLine, nullptr, 16);
                }
                catch (...)
                {
                    break;
                }
                if (chunkSz == 0)
                {
                    break;
                }
                if (toFile)
                {
                    bs.readNToFile(chunkSz, ofs);
                }
                else
                {
                    bs.readN(chunkSz, r.body);
                }
                bs.readLine(szLine);
            }
        }
        else
        {
            const auto it = hdrs.find("content-length");
            if (it != hdrs.end() && !it->second.empty())
            {
                size_t clen = 0;
                try
                {
                    clen = std::stoul(it->second);
                }
                catch (...)
                {
                }
                if (clen > 0)
                {
                    if (toFile)
                    {
                        bs.readNToFile(clen, ofs);
                    }
                    else
                    {
                        bs.readN(clen, r.body);
                    }
                }
            }
            else
            {
                if (toFile)
                {
                    bs.drainToFile(ofs);
                }
                else
                {
                    bs.drainTo(r.body);
                }
            }
        }
        return r;
    }

    Response doRequest(const std::string &host, int port,
                       const std::string &method, const std::string &path,
                       const std::string &body,
                       const std::string &ct,
                       const std::string *outFile)
    {
        Response fail;
        fail.status = -1;
        fail.body = "connection failed to " + host + ":" + std::to_string(port);
        int fd = tcpConnect(host, port);
        if (fd < 0)
        {
            return fail;
        }

        std::ostringstream req;
        req << method << " " << path << " HTTP/1.1\r\n"
            << "Host: " << host << ":" << port << "\r\n"
            << "Connection: close\r\n";
        if (!body.empty())
        {
            req << "Content-Length: " << body.size() << "\r\n";
            if (!ct.empty())
            {
                req << "Content-Type: " << ct << "\r\n";
            }
        }
        req << "\r\n";

        const std::string hdr = req.str();
        if (!sendAll(fd, hdr.c_str(), hdr.size()) ||
            (!body.empty() && !sendAll(fd, body.c_str(), body.size())))
        {
            close(fd);
            fail.body = "send failed";
            return fail;
        }
        BufferedSocket bs;
        bs.fd = fd;
        Response r = parseResponse(bs, outFile);
        close(fd);
        return r;
    }

    Response postFilePath(const std::string &host, int port,
                          const std::string &path, const std::string &filePath,
                          const std::string &ct)
    {
        std::ifstream ifs(filePath, std::ios::binary);
        if (!ifs.is_open())
        {
            return {-1, "Cannot open: " + filePath};
        }
        std::string data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        return doRequest(host, port, "POST", path, data, ct);
    }

    Response httpGet(const Config &c, const std::string &path, const std::string *outFile)
    {
        return doRequest(c.host, c.port, "GET", path, "", "", outFile);
    }

    Response httpPost(const Config &c, const std::string &path, const std::string &body,
                      const std::string &ct)
    {
        return doRequest(c.host, c.port, "POST", path, body, ct);
    }

    Response httpDelete(const Config &c, const std::string &path)
    {
        return doRequest(c.host, c.port, "DELETE", path);
    }

} // namespace cli
