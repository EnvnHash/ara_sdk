#ifdef ARA_USE_CURL

#include "NetworkTestCommon.h"

#include <Network/RestClient.h>
#include <Network/TCPListener.h>

using json   = nlohmann::json;
namespace fs = std::filesystem;

namespace ara {

using namespace nettest;

// ------------------------------------------------------------------ static helpers

TEST(RestClientTest, CurlWriterAppends) {
    std::string buf = "a";
    EXPECT_EQ(RestClient::curlWriter("bcd", 1, 3, &buf), 3);
    EXPECT_EQ(buf, "abcd");
    EXPECT_EQ(RestClient::curlWriter("xy", 2, 1, &buf), 2);
    EXPECT_EQ(buf, "abcdxy");
    EXPECT_EQ(RestClient::curlWriter("z", 1, 1, nullptr), 0);
}

TEST(RestClientTest, CurlWriteFile) {
    const auto path = fs::temp_directory_path() / ("ara_rest_" + generateUUID());
    FILE*      fp   = fopen(path.string().c_str(), "wb");
    ASSERT_NE(fp, nullptr);
    EXPECT_EQ(RestClient::curlWriteFile("hello", 1, 5, fp), 5u);
    fclose(fp);
    EXPECT_EQ(fs::file_size(path), 5u);
    fs::remove(path);
}

TEST(RestClientTest, AuthTokenAndPause) {
    RestClient rc;
    rc.setAuthToken("Bearer abc");
    EXPECT_EQ(rc.getAuthToken(), "Bearer abc");
    EXPECT_TRUE(rc.isInited());
}

// ------------------------------------------------------------------ requests against a local http server

class RestClientServerTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_TRUE(m_server.StartListen(0, [this](SOCKET s, sockaddr_in*) {
            auto req = readHttpRequest(s);
            {
                std::unique_lock l(m_mtx);
                m_requests.emplace_back(req);
            }

            if (req.path == "/json") {
                sendHttpResponse(s, 200, R"({"hello":"world","n":42})");
            } else if (req.path == "/echo") {
                sendHttpResponse(s, 200, json{{"method", req.method}, {"body", req.body}}.dump());
            } else if (req.path == "/badjson") {
                sendHttpResponse(s, 200, "{ this is not json");
            } else if (req.path == "/raw") {
                sendHttpResponse(s, 200, "raw bytes", "application/octet-stream");
            } else {
                sendHttpResponse(s, 404, "");
            }
        }));
        ASSERT_TRUE(waitFor([&] { return m_server.IsRunning(); }));
        m_base = "http://127.0.0.1:" + std::to_string(m_server.port());

        m_client.init();
    }

    void TearDown() override {
        m_client.stop();
        std::this_thread::sleep_for(50ms);  // let the thread pool finish its tasks
    }

    size_t requestCount() {
        std::unique_lock l(m_mtx);
        return m_requests.size();
    }

    HttpRequest lastRequest() {
        std::unique_lock l(m_mtx);
        return m_requests.empty() ? HttpRequest{} : m_requests.back();
    }

    ScopedListener<TCPListener> m_server;
    RestClient                  m_client;
    std::string                 m_base;
    std::mutex                  m_mtx;
    std::vector<HttpRequest>    m_requests;
};

TEST_F(RestClientServerTest, Get) {
    Conditional done;
    json        result;
    m_client.get(m_base + "/json", [&](json j) {
        result = std::move(j);
        done.notify();
    });
    done.wait(5000);

    ASSERT_FALSE(result.is_null());
    EXPECT_EQ(result["hello"], "world");
    EXPECT_EQ(result["n"], 42);
    EXPECT_EQ(lastRequest().method, "GET");
    EXPECT_EQ(lastRequest().headers["Accept"], "application/json");
}

TEST_F(RestClientServerTest, PostWithParamsAndAuthToken) {
    m_client.setAuthToken("Bearer token");

    Conditional done;
    json        result;
    m_client.post(json{{"a", 1}}, m_base + "/echo", [&](json j) {
        result = std::move(j);
        done.notify();
    });
    done.wait(5000);

    ASSERT_FALSE(result.is_null());
    EXPECT_EQ(result["method"], "POST");
    EXPECT_EQ(json::parse(result["body"].get<std::string>()), json({{"a", 1}}));
    EXPECT_EQ(lastRequest().headers["Authorization"], "Bearer token");
}

TEST_F(RestClientServerTest, PostWithoutParams) {
    Conditional done;
    json        result;
    m_client.post(m_base + "/echo", [&](json j) {
        result = std::move(j);
        done.notify();
    });
    done.wait(5000);

    ASSERT_FALSE(result.is_null());
    EXPECT_EQ(result["method"], "POST");
    EXPECT_EQ(result["body"], "");
}

TEST_F(RestClientServerTest, ErrorResponseDoesNotCallCallback) {
    std::atomic<bool> called{false};
    m_client.get(m_base + "/missing", [&](json) { called = true; });

    EXPECT_TRUE(waitFor([&] { return requestCount() > 0; }));
    std::this_thread::sleep_for(200ms);
    EXPECT_FALSE(called);
}

TEST_F(RestClientServerTest, InvalidJsonDoesNotCallCallback) {
    std::atomic<bool> called{false};
    m_client.get(m_base + "/badjson", [&](json) { called = true; });

    EXPECT_TRUE(waitFor([&] { return requestCount() > 0; }));
    std::this_thread::sleep_for(200ms);
    EXPECT_FALSE(called);

    // the client is still working afterward
    Conditional done;
    json        result;
    m_client.get(m_base + "/json", [&](json j) {
        result = std::move(j);
        done.notify();
    });
    done.wait(5000);
    EXPECT_EQ(result["hello"], "world");
}

TEST_F(RestClientServerTest, DownloadToBuffer) {
    Conditional done;
    std::string buffer;
    m_client.downloadToBuffer(m_base + "/raw", &buffer, [&](json) { done.notify(); });
    done.wait(5000);

    EXPECT_EQ(buffer, "raw bytes");
}

TEST_F(RestClientServerTest, DownloadToFile) {
    const auto path = fs::temp_directory_path() / ("ara_rest_dl_" + generateUUID());

    Conditional done;
    m_client.downloadToFile(m_base + "/raw", path.string(), [&](json) { done.notify(); });
    done.wait(5000);

    ASSERT_TRUE(fs::exists(path));
    std::ifstream f(path, std::ios::binary);
    std::string   content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    EXPECT_EQ(content, "raw bytes");
    fs::remove(path);
}

TEST_F(RestClientServerTest, PausedClientIgnoresCalls) {
    m_client.pause();
    std::atomic<bool> called{false};
    m_client.get(m_base + "/json", [&](json) { called = true; });
    std::this_thread::sleep_for(200ms);
    EXPECT_FALSE(called);
    EXPECT_EQ(requestCount(), 0u);
}

}  // namespace ara

#endif
