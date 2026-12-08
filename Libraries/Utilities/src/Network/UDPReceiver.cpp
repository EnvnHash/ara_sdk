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

#include <Network/UDPReceiver.h>
#include <Network/NetworkCommon.h>

namespace ara {

bool UDPReceiver::StartListen(int port, std::function<void(char *, int, sockaddr_in *)> const &f) {
    if (m_Socket || port < 0) {
        return false;
    }

    m_OnReceive = f;
    m_Port      = port;

    if ((m_Socket = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        m_Socket = 0;
        return false;
    }

    sockaddr_in sa{};
    int         reuseaddr = 1;

    sa.sin_family      = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port        = htons(m_Port);

    setsockopt(m_Socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char *>(&reuseaddr), sizeof(reuseaddr));

    if (::bind(m_Socket.load(), reinterpret_cast<struct sockaddr *>(&sa), sizeof(sa))) {
        closesocket(m_Socket);
        m_Socket = 0;
        return false;
    }

    return Start();
}

bool UDPReceiver::OnCycleStop() {
    // closing the socket unblocks the cycle; take ownership so that OnCycle() doesn't close it a second time
    const SOCKET s = m_Socket.exchange(0);
    if (!s) {
        return false;
    }

    closesocket(s);
    return true;
}

bool UDPReceiver::OnCycle() {
    int         ret;
    char        buff[520];
    sockaddr_in sf{};
    int         sfsize = sizeof(sf);

    const SOCKET sock = m_Socket;

    do {
        if ((ret = recvfrom(sock, (char *)buff, 512, 0, reinterpret_cast<sockaddr *>(&sf), (socklen_t *)&sfsize)) > 0) {
            buff[ret] = 0;

            if (m_OnReceive) {
                m_OnReceive(buff, ret, &sf);
            }

            OnReceive(buff, ret, &sf);
        }

    } while (ret > 0 && (m_CycleState == CycleState::running));

    // only close if OnCycleStop() didn't already do it
    if (const SOCKET s = m_Socket.exchange(0)) {
        closesocket(s);
    }

    return true;
}

}
