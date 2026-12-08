//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//

#include <Network/TCPLineCmdListener.h>
#include <Network/NetworkCommon.h>

namespace ara {

bool TCPLineCmdListener::StartListen(int                                                                   port,
                                     std::function<void(SOCKET s, std::string &cmd, sockaddr_in *)> const &f) {
    if (m_Socket) return false;

    if (port < 0) return false;

    m_OnReceive = f;
    m_Port      = port;

    if ((m_Socket = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        m_Socket = 0;
        return false;
    }

    sockaddr_in sa{};

    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port        = htons(m_Port);

    if (::bind(m_Socket.load(), (struct sockaddr *)&sa, sizeof(sa))) {
        closesocket(m_Socket);
        m_Socket = 0;
        return false;
    }

    int max_conn = 16;

    if (listen(m_Socket, max_conn)) {
        closesocket(m_Socket);
        m_Socket = 0;

        return false;
    }

    return Start();
}

bool TCPLineCmdListener::OnCycleStop() {
    // closing the socket unblocks the cycle; take ownership so that OnCycle() doesn't close it a second time
    const SOCKET s = m_Socket.exchange(0);
    if (!s) {
        return false;
    }

    closesocket(s);
    return true;
}

bool TCPLineCmdListener::OnCycle() {
    const SOCKET listenSock = m_Socket;
    SOCKET       ns;
    sockaddr_in  addr{};
    int         addr_size = sizeof(sockaddr_in);

    do {
        if ((ns = accept(listenSock, (sockaddr *)&addr, (socklen_t *)&addr_size)) != INVALID_SOCKET) {
            std::thread(&TCPLineCmdListener::ProcessConnection, this, ns, addr).detach();
        }
    } while (ns != INVALID_SOCKET && (m_CycleState == CycleState::running));

    // only close if OnCycleStop() didn't already do it
    if (const SOCKET s = m_Socket.exchange(0)) {
        closesocket(s);
    }

    return true;
}

void TCPLineCmdListener::ProcessConnection(SOCKET s, sockaddr_in sa) {
    std::string cmd;
    int         ret;
    char        ch, lch = 0;

    do {
        if ((ret = recv(s, &ch, 1, 0)) > 0) {
            if (ch >= 32)
                cmd += ch;
            else {
                if (ch == '\n' && lch == '\r') {
                    ProcessReceive(s, cmd, &sa);
                    break;  // one command per connection, the socket is closed below
                } else
                    lch = ch;
            }
        }

    } while (ret > 0);

    closesocket(s);
}

void TCPLineCmdListener::ProcessReceive(SOCKET s, std::string &cmd, sockaddr_in *sa) {
    if (m_OnReceive) {
        m_OnReceive(s, cmd, sa);
    }

    OnReceive(s, cmd, sa);
}
}  // namespace ara