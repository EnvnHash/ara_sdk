#include "NetworkTestCommon.h"

#include <Network/MicroHttpConnection.h>
#include <Network/MicroHttpContent.h>
#include <Network/MicroHttpContentRaw.h>
#include <Network/MicroHttpServer.h>

#ifndef _WIN32
#include <sys/socket.h>
#endif

namespace fs = std::filesystem;

namespace ara {

using namespace nettest;
using namespace microhttp;

// ------------------------------------------------------------------ helpers

TEST(MicroHttpTest, UtilParse) {
    std::string name, val, src = "key=value=more";
    utilParse(name, val, src);
    EXPECT_EQ(name, "key");
    EXPECT_EQ(val, "value=more");

    name.clear();
    val = "untouched";
    src = "novalue";
    utilParse(name, val, src);
    EXPECT_EQ(name, "novalue");
    EXPECT_EQ(val, "untouched");

    src = "a:b";
    utilParse(name, val, src, ':');
    EXPECT_EQ(name, "a");
    EXPECT_EQ(val, "b");
}

TEST(MicroHttpTest, GetQPar) {
    const std::string line = R"(Content-Disposition: form-data; name="field"; filename="file.txt")";
    EXPECT_EQ(Conn::getQPar(line, "name=\""), "field");
    EXPECT_EQ(Conn::getQPar(line, "filename=\""), "file.txt");
    EXPECT_EQ(Conn::getQPar(line, "missing=\""), "");
    EXPECT_EQ(Conn::getQPar(line, ""), "");
}

// ------------------------------------------------------------------ Content

TEST(MicroHttpContentTest, Accessors) {
    Content c;
    EXPECT_EQ(c.getData(), nullptr);
    EXPECT_EQ(c.getSize(), 0);

    EXPECT_TRUE(c.setName("n"));
    EXPECT_TRUE(c.setType("text/plain"));
    EXPECT_TRUE(c.setFileName("f.txt"));
    EXPECT_EQ(c.getName(), "n");
    EXPECT_EQ(c.getType(), "text/plain");
    EXPECT_EQ(c.getFileName(), "f.txt");

    uint8_t data[] = {1, 2, 3};
    EXPECT_TRUE(c.setData(data, 3));
    EXPECT_EQ(c.getData(), data);
    EXPECT_EQ(c.getSize(), 3);
}

TEST(MicroHttpContentTest, StoreToFile) {
    const auto path = fs::temp_directory_path() / ("ara_microhttp_" + generateUUID() + ".bin");

    Content empty;
    EXPECT_FALSE(empty.storeToFile(path));
    EXPECT_FALSE(fs::exists(path));

    std::string payload = "some payload";
    Content     c;
    c.setData(reinterpret_cast<uint8_t*>(payload.data()), static_cast<int>(payload.size()));
    ASSERT_TRUE(c.storeToFile(path));

    std::ifstream f(path, std::ios::binary);
    std::string   read((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    EXPECT_EQ(read, payload);

    fs::remove(path);
}

// ------------------------------------------------------------------ RawContent

#ifndef _WIN32
class MicroHttpRawContentTest : public ::testing::Test {
protected:
    void SetUp() override { ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, m_fds), 0); }

    void TearDown() override {
        close(m_fds[0]);
        close(m_fds[1]);
    }

    void load(const std::string& data) {
        ASSERT_TRUE(sendAll(m_fds[1], data));
        ASSERT_TRUE(m_raw.readContentData(m_fds[0], static_cast<uint32_t>(data.size())));
    }

    int        m_fds[2]{};
    RawContent m_raw;
};

TEST_F(MicroHttpRawContentTest, ReadContentData) {
    load("0123456789");
    EXPECT_EQ(m_raw.getSize(), 10);
    EXPECT_EQ(std::string(reinterpret_cast<char*>(m_raw.getData()), 10), "0123456789");
}

TEST_F(MicroHttpRawContentTest, ReadContentDataFailsIfPeerCloses) {
    sendAll(m_fds[1], "abc");
    shutdown(m_fds[1], SHUT_WR);
    EXPECT_FALSE(m_raw.readContentData(m_fds[0], 10));
}

TEST_F(MicroHttpRawContentTest, ReadLine) {
    load("first\r\nsecond\r\n\r\nrest");

    std::string line;
    EXPECT_EQ(m_raw.readLine(line), 5);
    EXPECT_EQ(line, "first");
    EXPECT_EQ(m_raw.readLine(line), 6);
    EXPECT_EQ(line, "second");
    EXPECT_EQ(m_raw.readLine(line), 0);
    EXPECT_EQ(line, "");

    // no line break until the end
    EXPECT_EQ(m_raw.readLine(line), -2);

    m_raw.reset();
    EXPECT_EQ(m_raw.getCurrentPos(), 0);
    EXPECT_EQ(m_raw.readLine(line, 0), -1);
}

TEST_F(MicroHttpRawContentTest, MoveToNextBoundary) {
    load("--XYZ\r\npart1\r\n--XYZ\r\npart2\r\n--XYZ--\r\n");

    EXPECT_EQ(m_raw.moveToNextBoundary(), -1);  // no boundary set

    m_raw.setBoundary("--XYZ");
    EXPECT_EQ(m_raw.moveToNextBoundary(), 7);
    EXPECT_EQ(m_raw.moveToNextBoundary(), 21);
    EXPECT_EQ(m_raw.moveToNextBoundary(), -4);  // end boundary
}

TEST_F(MicroHttpRawContentTest, MoveToNextBoundaryNotFound) {
    load("no boundary in here");
    m_raw.setBoundary("--XYZ");
    EXPECT_EQ(m_raw.moveToNextBoundary(), -3);
}

TEST_F(MicroHttpRawContentTest, BoundaryAndLineBreakChecks) {
    RawContent rc;
    EXPECT_TRUE(rc.isEndBoundary("a--", 1));
    EXPECT_FALSE(rc.isEndBoundary("a-b", 1));
    EXPECT_TRUE(rc.isLineBreak("x\r\n", 1));
    EXPECT_FALSE(rc.isLineBreak("x\n\r", 1));
}
#endif

// ------------------------------------------------------------------ Server / Conn

class MicroHttpServerTest : public ::testing::Test {
protected:
    struct Captured {
        std::string                         method, uri, http, from, host, file;
        std::vector<std::string>            params;
        std::vector<std::shared_ptr<Content>> content;
        std::vector<std::string>            contentData;
    };

    void startServer(int responseCode = 200, std::string body = "response body") {
        ASSERT_TRUE(m_server.Start(0, [this, responseCode, body](Conn& conn) {
            Captured c;
            c.method = conn.getMethod();
            c.uri    = conn.getURI();
            c.http   = conn.getHTTP();
            c.from   = conn.getFromAddr();
            c.host   = conn.getHdrValue("Host");
            conn.ParseURI(c.file, c.params);
            c.content = conn.m_Content;
            for (auto& it : conn.m_Content) {  // the data pointers are only valid during the callback
                c.contentData.emplace_back(reinterpret_cast<char*>(it->getData()), it->getSize());
            }
            {
                std::unique_lock l(m_mtx);
                m_captured = std::move(c);
            }
            (void)conn.SendResponse(responseCode, body);
            m_called = true;
        }));
        ASSERT_TRUE(waitFor([&] { return m_server.IsRunning(); }));
        m_port = m_server.port();
        ASSERT_GT(m_port, 0);
    }

    ScopedListener<Server> m_server;
    int                    m_port = 0;
    std::mutex             m_mtx;
    Captured               m_captured;
    std::atomic<bool>      m_called{false};
};

TEST_F(MicroHttpServerTest, GetRequest) {
    startServer();

    const auto resp = rawRequest(m_port, "GET /some/file.html?a=1&b=two HTTP/1.1\r\nHost: localhost\r\n\r\n");
    ASSERT_TRUE(m_called);

    EXPECT_EQ(m_captured.method, "GET");
    EXPECT_EQ(m_captured.uri, "some/file.html?a=1&b=two");
    EXPECT_EQ(m_captured.http, "HTTP/1.1");
    EXPECT_EQ(m_captured.from, "127.0.0.1");
    EXPECT_EQ(m_captured.host, "localhost");
    EXPECT_EQ(m_captured.file, "some/file.html");
    EXPECT_EQ(m_captured.params, (std::vector<std::string>{"a=1", "b=two"}));
    EXPECT_TRUE(m_captured.content.empty());

    EXPECT_TRUE(resp.starts_with("HTTP/1.1 200 \r\n"));
    EXPECT_NE(resp.find("Content-Length: 13"), std::string::npos);
    EXPECT_TRUE(resp.ends_with("\r\n\r\nresponse body"));

    EXPECT_GT(m_server.getRecvCount(), 0);
}

TEST_F(MicroHttpServerTest, ParseUriWithoutParameters) {
    startServer();
    rawRequest(m_port, "GET /index.html HTTP/1.1\r\n\r\n");
    ASSERT_TRUE(m_called);
    EXPECT_EQ(m_captured.file, "index.html");
    EXPECT_TRUE(m_captured.params.empty());
}

TEST_F(MicroHttpServerTest, ErrorResponseCode) {
    startServer(404, "");
    const auto resp = rawRequest(m_port, "GET /nothing HTTP/1.1\r\n\r\n");
    EXPECT_TRUE(resp.starts_with("HTTP/1.1 404 \r\n"));
    EXPECT_TRUE(resp.ends_with("Content-Length: 0\r\n\r\n"));
}

TEST(MicroHttpSendTest, SendOkAndSendError) {
    ScopedListener<Server> server;
    ASSERT_TRUE(server.Start(0, [](Conn& conn) {
        if (conn.getURI() == "ok") {
            (void)conn.SendOK();
        } else {
            (void)conn.SendError(503);
        }
    }));
    ASSERT_TRUE(waitFor([&] { return server.IsRunning(); }));

    const auto ok = rawRequest(server.port(), "GET /ok HTTP/1.1\r\n\r\n");
    EXPECT_TRUE(ok.starts_with("HTTP/1.1 200 \r\n"));
    EXPECT_TRUE(ok.ends_with("Content-Length: 0\r\n\r\n"));

    const auto err = rawRequest(server.port(), "GET /fail HTTP/1.1\r\n\r\n");
    EXPECT_TRUE(err.starts_with("HTTP/1.1 503 \r\n"));
}

TEST_F(MicroHttpServerTest, PostRawBody) {
    startServer();

    const std::string body = R"({"key":"value"})";
    rawRequest(m_port, "POST /api HTTP/1.1\r\nContent-Type: application/json\r\nContent-Length: " +
                           std::to_string(body.size()) + "\r\n\r\n" + body);
    ASSERT_TRUE(m_called);

    EXPECT_EQ(m_captured.method, "POST");
    ASSERT_EQ(m_captured.content.size(), 1u);
    EXPECT_EQ(m_captured.content[0]->getType(), "application/json");
    EXPECT_EQ(m_captured.contentData[0], body);
}

TEST_F(MicroHttpServerTest, PostMultipartFormData) {
    startServer();

    const std::string body =
        "--XYZ\r\n"
        "Content-Disposition: form-data; name=\"field1\"\r\n"
        "\r\n"
        "value1\r\n"
        "--XYZ\r\n"
        "Content-Disposition: form-data; name=\"upload\"; filename=\"a.txt\"\r\n"
        "Content-Type: text/plain\r\n"
        "\r\n"
        "file data\r\n"
        "--XYZ--\r\n";

    rawRequest(m_port, "POST /upload HTTP/1.1\r\nContent-Type: multipart/form-data; boundary=XYZ\r\nContent-Length: " +
                           std::to_string(body.size()) + "\r\n\r\n" + body);
    ASSERT_TRUE(m_called);

    ASSERT_EQ(m_captured.content.size(), 2u);
    EXPECT_EQ(m_captured.content[0]->getName(), "field1");
    EXPECT_EQ(m_captured.content[0]->getFileName(), "");
    EXPECT_EQ(m_captured.contentData[0], "value1");

    EXPECT_EQ(m_captured.content[1]->getName(), "upload");
    EXPECT_EQ(m_captured.content[1]->getFileName(), "a.txt");
    EXPECT_EQ(m_captured.content[1]->getType(), "text/plain");
    EXPECT_EQ(m_captured.contentData[1], "file data");
}

TEST_F(MicroHttpServerTest, IncompleteRequestIsIgnored) {
    startServer();

    const auto s = connectLocal(m_port);
    ASSERT_NE(s, INVALID_SOCKET);
    sendAll(s, "garbage\r\n\r\n");
    const auto resp = recvAll(s);
    closesocket(s);

    EXPECT_TRUE(resp.empty());
    EXPECT_FALSE(m_called);
}

}  // namespace ara
