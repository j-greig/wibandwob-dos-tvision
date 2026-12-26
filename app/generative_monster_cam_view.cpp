// Monster cam: a small face that follows the one the webcam worker sees.
// The worker (app/tools/face_worker.py) sends frames to /tmp/face_monster_cam.sock.
#include "desk_clock.h"
#include "art_view.h"
#include "art_windows.h"

#include <chrono>
#include <cstring>

#ifndef _WIN32
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#endif

using namespace art;

namespace {

unsigned long clockMs() {
    return (unsigned long)std::chrono::duration_cast<std::chrono::milliseconds>(
        ww::Clock::now().time_since_epoch()).count();
}

class TGenerativeMonsterCamView : public TArtView {
public:
    explicit TGenerativeMonsterCamView(const TRect& r) : TArtView(r, "monster_cam", 80) {}
#ifndef _WIN32
    ~TGenerativeMonsterCamView() override { if (sockFd >= 0) close(sockFd); }
#endif
    void draw() override;
    std::string describeState() const override;
private:
    void step() override { ++frame; pollSocket(); }
    bool key(char ch) override;
    bool pollSocket();

    bool debugHud {true};

    // Latest frame buffer (luminance 0..255)
    int camW {0}, camH {0};
    std::vector<unsigned char> cam;
    bool hasFace {false};
    int faceX {0}, faceY {0}, faceW {0}, faceH {0};
    bool blink {false};

    // Socket state
    int sockFd {-1};
    std::string inHdr;
    std::vector<unsigned char> inPayload;
    int needBytes {0};
    std::string connectionStatus {"connecting"};

    // Stats
    unsigned long framesRx {0};
    unsigned long framesSinceTick {0};
    unsigned long lastTickMs {0};
    float rxFps {0.f};

    // Smoothed face tracking (view-space)
    float smVX {-1.f}, smVY {-1.f};
    int outVX {-1};
    int outVY {-1};
};

} // namespace

bool TGenerativeMonsterCamView::pollSocket(){
#ifndef _WIN32
    // Best-effort lazy connect with retry
    if (sockFd < 0){
        static unsigned long lastTryMs = 0;
        auto nowMs = clockMs();

        // Only retry every 500ms to avoid spamming
        if (nowMs - lastTryMs < 500) return false;
        lastTryMs = nowMs;

        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd >= 0){
            sockaddr_un addr; std::memset(&addr, 0, sizeof(addr)); addr.sun_family = AF_UNIX;
            std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", "/tmp/face_monster_cam.sock");
            if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0){
                int flags = fcntl(fd, F_GETFL, 0); fcntl(fd, F_SETFL, flags | O_NONBLOCK);
                sockFd = fd; inHdr.clear(); inPayload.clear(); needBytes = 0;
                connectionStatus = "connected";
            } else {
                close(fd);
                connectionStatus = "failed";
            }
        } else {
            connectionStatus = "socket_error";
        }
    }
    if (sockFd < 0) return false;

    // Read header line if we don't know expected payload size
    if (needBytes == 0){
        char buf[512]; int n = (int)::read(sockFd, buf, sizeof(buf));
        if (n <= 0) {
            if (n < 0 && errno == EAGAIN) return false; // Non-blocking, no data
            // Connection lost
            close(sockFd); sockFd = -1; connectionStatus = "disconnected";
            return false;
        }
        inHdr.append(buf, buf + n);
        auto pos = inHdr.find('\n');
        if (pos != std::string::npos){
            std::string header = inHdr.substr(0, pos);
            inHdr.erase(0, pos+1);
            // crude parse for w,h,has_face,bbox,blink
            int w=0,h=0; hasFace=false; faceX=faceY=faceW=faceH=0; blink=false;
            auto findInt=[&](const char* key,int &out){ size_t k=header.find(key); if(k==std::string::npos) return; size_t c=header.find(':',k); if(c!=std::string::npos){ out=std::atoi(header.c_str()+c+1);} };
            auto findBool=[&](const char* key,bool &out){ size_t k=header.find(key); if(k==std::string::npos) return; size_t c=header.find(':',k); if(c!=std::string::npos){ out= (header.find("true",c)!=std::string::npos); } };
            findInt("\"w\"", w); findInt("\"h\"", h); findBool("\"has_face\"", hasFace); findBool("\"blink\"", blink);
            if (hasFace){
                size_t b=header.find("\"bbox\""); if(b!=std::string::npos){ size_t lb=header.find('[',b); size_t rb=header.find(']',lb); if(lb!=std::string::npos && rb!=std::string::npos){ std::string arr=header.substr(lb+1, rb-lb-1); sscanf(arr.c_str(), "%d,%d,%d,%d", &faceX,&faceY,&faceW,&faceH); } }
            }
            if (w>0 && h>0){
                camW=w; camH=h; needBytes = w*h; inPayload.clear(); inPayload.reserve(needBytes);
                // Move any leftover bytes from inHdr (which could be start of payload) into inPayload
                if (!inHdr.empty()){
                    size_t take = std::min((size_t)needBytes, inHdr.size());
                    inPayload.insert(inPayload.end(), (unsigned char*)inHdr.data(), (unsigned char*)inHdr.data()+take);
                    inHdr.erase(0, take);
                }
            }
            return true; // Successfully processed header
        }
    }
    // Read payload
    if (needBytes > 0){
        unsigned char buf[4096]; int n = (int)::read(sockFd, buf, std::min<int>(sizeof(buf), needBytes - (int)inPayload.size()));
        if (n < 0 && errno == EAGAIN) return false; // Non-blocking, no data
        if (n <= 0) {
            // Connection lost
            close(sockFd); sockFd = -1; connectionStatus = "disconnected";
            return false;
        }
        inPayload.insert(inPayload.end(), buf, buf+n);
        if ((int)inPayload.size() >= needBytes){ cam.swap(inPayload); needBytes = 0; ++framesRx; ++framesSinceTick; return true; }
    }
#endif
    return false;
}

void TGenerativeMonsterCamView::draw(){
    const int W = size.x, H = size.y;
    if (W <= 0 || H <= 0) return;
    const TColorAttr grey = ink(0xD2D2D2, 0);
    for (int y = 0; y < H; ++y) { TDrawBuffer b; b.moveChar(0, ' ', grey, W); writeLine(0, y, W, 1, b); }
    // Text from a column to the end of the row.
    auto put = [&](int x, int y, const char* text) {
        TDrawBuffer b;
        x += b.moveCStr(x, text, TAttrPair{grey, grey}, W - x);
        if (x < W) b.moveChar(x, ' ', grey, (ushort)(W - x));
        writeLine(0, y, W, 1, b);
    };

    const unsigned long now = clockMs();
    if (lastTickMs == 0) lastTickMs = now;
    if (now - lastTickMs >= 900) { rxFps = framesSinceTick * 1000.0f / (now - lastTickMs); framesSinceTick = 0; lastTickMs = now; }

    // The face goes where the camera sees one, mirrored, so that moving right moves it right.
    const bool seen = hasFace && camW > 0 && camH > 0 && (int)cam.size() == camW * camH;
    int toX = smVX >= 0 ? (int)std::round(smVX) : W / 2;
    int toY = smVY >= 0 ? (int)std::round(smVY) : std::max(0, std::min(H - 3, H / 2 - 1));
    if (seen) {
        toX = std::max(0, std::min(W - 1, W - 1 - (int)std::round((faceX + faceW / 2) * (W / (float)camW))));
        toY = std::max(0, std::min(H - 3, (int)std::round((faceY + faceH / 2) * (H / (float)camH)) - 1));
    }
    if (smVX < 0.f || smVY < 0.f) { smVX = (float)toX; smVY = (float)toY; }
    else { smVX += 0.12f * (toX - smVX); smVY += 0.12f * (toY - smVY); }
    // It stays put until it has drifted a cell, or one hundredth of the width and two of the height.
    const float dbx = std::max(1.0f, 0.01f * W), dby = std::max(1.0f, 0.02f * H);
    if (outVX < 0 || std::fabs(smVX - outVX) >= dbx) outVX = (int)std::round(smVX);
    if (outVY < 0 || std::fabs(smVY - outVY) >= dby) outVY = (int)std::round(smVY);
    outVX = std::max(0, std::min(W - 1, outVX));
    outVY = std::max(0, std::min(H - 3, outVY));

    const char* const face[] = {blink ? "      ═    " : "    👁️═👁️  ", "∿∿∿👃∿∿∿", "    👅    "};
    int width = 0;
    for (const char* row : face) width = std::max(width, strwidth(row));
    for (int i = 0; i < 3 && outVY + i < H; ++i) put(std::max(0, std::min(W - width, outVX - width / 2)), outVY + i, face[i]);

    if (!debugHud) return;
    char hud[4][128];
    std::snprintf(hud[0], sizeof hud[0], "MonsterCam | sock:%s cam:%dx%d fps:%.1f", connectionStatus.c_str(), camW, camH, rxFps);
    std::snprintf(hud[1], sizeof hud[1], "face:%s blink:%s bbox:%d,%d %dx%d sm:(%.1f,%.1f) out:(%d,%d)",
                  hasFace ? "yes" : "no", blink ? "yes" : "no", faceX, faceY, faceW, faceH, smVX, smVY, outVX, outVY);
    std::snprintf(hud[2], sizeof hud[2], "deadband col=%.1f row=%.1f", dbx, dby);
    std::snprintf(hud[3], sizeof hud[3], "keys: v=HUD +/- speed Space=pause r=reset");
    for (int i = 0; i < 4 && i < H; ++i) put(0, i, hud[i]);
}

bool TGenerativeMonsterCamView::key(char ch) {
    switch (ch) {
        case '+': case '=': setPeriod(std::min(200u, periodMs+5)); break;
        case '-': case '_': setPeriod(std::max(20u, periodMs>5?periodMs-5:periodMs)); break;
        case 'v': case 'V': debugHud = !debugHud; break;
        case 'r':
            // Reset everything including socket connection
            cam.clear(); camW=camH=0; hasFace=false;
            if (sockFd >= 0) { close(sockFd); sockFd = -1; }
            connectionStatus = "connecting";
            inHdr.clear(); inPayload.clear(); needBytes = 0;
            break;
        default: return false;
    }
    return true;
}

std::string TGenerativeMonsterCamView::describeState() const {
    std::string s = "monster cam at frame " + std::to_string(frame) + "; camera " + connectionStatus + ", " +
                    std::to_string(framesRx) + " camera frames received; ";
    s += hasFace ? "a face at " + std::to_string(faceX) + "," + std::to_string(faceY) : std::string("no face seen");
    return s;
}

TWindow* createGenerativeMonsterCamWindow(const TRect& bounds) { return artWindow<TGenerativeMonsterCamView>(bounds); }
