#include "novapulse/c/wan.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    np_public_key key;
    memset(&key, 7, sizeof(key));
    np_wan_peer_state peer;
    np_wan_peer_init(&peer, 3u, 0x0100007fu, 9003u, 1234u);
    peer.identity_digest = np_wan_identity_digest(1u, 2u, 3u, 0x0100007fu, 9003u, &key, 1234u);
    if (peer.identity_digest == 0u) return 1;
    np_wan_peer_observe(&peer, 1000u, 25000u, 120);
    if (peer.quality != NP_WAN_QUALITY_EXCELLENT) return 2;
    if (np_wan_route_score(&peer, 1000u) <= 0) return 3;
    np_wan_peer_observe(&peer, 2000u, 2000000u, -800);
    if (!np_wan_peer_should_quarantine(&peer, 2000u, -500, 1000000u)) return 4;
    np_wan_peer_quarantine(&peer, 2000u, 5000u);
    if (peer.quality != NP_WAN_QUALITY_QUARANTINED) return 5;
    if (np_wan_route_score(&peer, 3000u) > -999999) return 6;
    if (np_wan_quality_name(peer.quality)[0] != 'q') return 7;
    puts("wantest PASS");
    return 0;
}
