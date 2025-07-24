/**
 ****************************************************************************************
 *
 * @file bk_modem_netif.c
 *
 * @brief Interface with PPP, lwip, netif, network-related ports, and external PPP interface encapsulation.
 *
 ****************************************************************************************
 */
#include "lwip/dns.h"
#include "netif/ppp/pppapi.h"
#include "netif/ppp/pppos.h"
#include <../../lwip_intf_v2_1/lwip-2.1.2/port/net.h>
#include <string.h>
#include "lwip/ip6_addr.h"
#include "components/log.h"
#include <components/event.h>
#include <components/netif.h>
#include <components/netif_types.h>
#include "common/bk_err.h"
#include "bk_modem_dte.h"

#if CONFIG_LWIP_PPP_SUPPORT
#include "tkl_cellular.h"
extern TKL_CELLULAR_STATUS_CHANGE_CB ppp_netif_link_chg_cb;

#if PPP_SUPPORT && PPP_AUTH_SUPPORT
typedef struct {
    struct tcpip_api_call_data call;
    ppp_pcb *ppp;
    u8_t authtype;
    const char *user;
    const char *passwd;
} set_auth_msg_t;

int bk_modem_ppp_netif_event_cb(void *arg, event_module_t event_module,
					   int event_id, void *event_data);

static err_t pppapi_do_ppp_set_auth(struct tcpip_api_call_data *m)
{
    set_auth_msg_t *msg = (set_auth_msg_t *)m;
    ppp_set_auth(msg->ppp, msg->authtype, msg->user, msg->passwd);
    return ERR_OK;
}

static void pppapi_set_auth(ppp_pcb *pcb, u8_t authtype, const char *user, const char *passwd)
{
    set_auth_msg_t msg = { .ppp = pcb, .authtype = authtype, .user = user, .passwd = passwd};
    tcpip_api_call(pppapi_do_ppp_set_auth, &msg.call);
}
#endif // PPP_SUPPORT && PPP_AUTH_SUPPORT

/**
 * @brief lwip callback from PPP client used here to produce PPP error related events,
 * as well as some IP events
 */
static void on_ppp_status_changed(ppp_pcb *pcb, int err_code, void *ctx)
{
    struct netif *netif = pcb->netif;
    netif_event_got_ip4_t event_data = {0};

    switch (err_code) {
        case PPPERR_NONE:
            event_data.netif_if = NETIF_IF_PPP;
            BK_MODEM_LOGI("Connected\r\n");
            BK_MODEM_LOGI("IP address: %s\r\n", ip4addr_ntoa(netif_ip4_addr(netif)));
            BK_MODEM_LOGI("Gateway: %s\r\n", ip4addr_ntoa(netif_ip4_gw(netif)));
            BK_MODEM_LOGI("Netmask: %s\r\n", ip4addr_ntoa(netif_ip4_netmask(netif)));
#if IP_NAPT
extern const ip_addr_t *sta_dns;
            sta_dns = dns_getserver(0);
            BK_MODEM_LOGI("DNS Server: %s 0x%x\r\n", ip4addr_ntoa((const ip4_addr_t *)&sta_dns->addr), sta_dns->addr);
#endif
            bk_event_post(EVENT_MOD_NETIF, EVENT_NETIF_GOT_IP4,
				&event_data, sizeof(event_data), BEKEN_NEVER_TIMEOUT);
            break;
        case PPPERR_PARAM:
            BK_MODEM_LOGI("Invalid parameter\r\n");
            break;
        case PPPERR_OPEN:
            BK_MODEM_LOGI("Unable to open PPP session\r\n");
            break;
        case PPPERR_DEVICE:
            BK_MODEM_LOGI("Invalid I/O device for PPP\r\n");
            break;
        case PPPERR_ALLOC:
            BK_MODEM_LOGI("Unable to allocate resources\r\n");
            break;
        case PPPERR_USER: /* User interrupt */
            BK_MODEM_LOGI("User interrupt\r\n");
            break;
        case PPPERR_CONNECT: /* Connection lost */
            BK_MODEM_LOGI("Connection lost\r\n");
            //TODO post connection lost event
			bk_modem_set_state(PPP_STOP);
            bk_modem_send_msg(MSG_PPP_STOP, ABNORMAL_STOP,0,0);
            ppp_netif_link_chg_cb(TKL_CELLULAR_LINK_DOWN);
            return;

        case PPPERR_AUTHFAIL:
            BK_MODEM_LOGE("Failed authentication challenge\r\n");
            ///bk_modem_send_msg(MSG_PPP_STOP, 0,0,0);
            ///maybe need to stop PPP and restart
            break;
        case PPPERR_PROTOCOL:
            BK_MODEM_LOGE("Failed to meet protocol\r\n");
            break;
        case PPPERR_PEERDEAD:
            BK_MODEM_LOGE("Connection timeout\r\n");
            break;
        case PPPERR_IDLETIMEOUT:
            BK_MODEM_LOGE("Idle Timeout\r\n");
            break;
        case PPPERR_CONNECTTIME:
            BK_MODEM_LOGE("Max connect time reached\r\n");
            break;
        case PPPERR_LOOPBACK:
            BK_MODEM_LOGE("Loopback detected\r\n");
            break;
        default:
            BK_MODEM_LOGE("Unknown error code %d\r\n", err_code);
            break;
    }
}

#if PPP_NOTIFY_PHASE
/**
 * @brief Notify phase callback which is called on each PPP internal state change
 *
 * @param pcb PPP control block
 * @param phase Phase ID
 * @param ctx Context of callback
 */
static void on_ppp_notify_phase(ppp_pcb *pcb, u8_t phase, void *ctx)
{
    switch (phase) {
        case PPP_PHASE_DEAD:
            BK_MODEM_LOGD("Phase Dead\r\n");
            break;
        case PPP_PHASE_INITIALIZE:
            BK_MODEM_LOGD("Phase Start\r\n");
            break;
        case PPP_PHASE_ESTABLISH:
            BK_MODEM_LOGD("Phase Establish\r\n");
            break;
        case PPP_PHASE_AUTHENTICATE:
            BK_MODEM_LOGD("Phase Authenticate\r\n");
            break;
        case PPP_PHASE_NETWORK:
            BK_MODEM_LOGD("Phase Network\r\n");
            break;
        case PPP_PHASE_RUNNING:
            BK_MODEM_LOGD("Phase Running\r\n");
            break;
        case PPP_PHASE_TERMINATE:
            BK_MODEM_LOGD("Phase Terminate\r\n");
            break;
        case PPP_PHASE_DISCONNECT:
            BK_MODEM_LOGD("Phase Disconnect\r\n");
            break;
        default:
            BK_MODEM_LOGW("Phase Unknown: %d\r\n", phase);
            break;
    }
}
#endif // PPP_NOTIFY_PHASE

/**
 * @brief PPP low level output callback used to transmit data using standard esp-netif interafce
 *
 * @param pcb PPP control block
 * @param data Buffer to write to serial port
 * @param len Length of the data buffer
 * @param ctx Context of callback
 *
 * @return uint32_t Length of data successfully sent
 */
static uint32_t pppos_low_level_output(ppp_pcb *pcb, uint8_t *data, uint32_t len, void *netif)
{
    bk_modem_dte_send_data(len, data, PPP_DATA_MODE);
    //TODO need to return bk_modem_dte_send_data 
    return len;
}

bk_err_t bk_modem_netif_ppp_set_auth(uint8_t authtype, const char *user, const char *passwd)
{
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    if (!ppp) {
        BK_MODEM_LOGE("%s, %d\r\n", __func__, __LINE__);
        return BK_FAIL;
    }
#if PPP_AUTH_SUPPORT
    pppapi_set_auth(ppp, authtype, user, passwd);
    return BK_OK;
#else
    BK_MODEM_LOGE("%s failed: No authorisation enabled in menuconfig\r\n", __func__);
    return BK_FAIL;
#endif
}

void bk_modem_netif_ppp_set_default_netif(void)
{
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    if (!ppp) {
        BK_MODEM_LOGE("%s, %d\r\n", __func__, __LINE__);
        return;
    }
    ppp_set_default(ppp);
}

int bk_modem_ppp_netif_event_cb(void *arg, event_module_t event_module,
					   int event_id, void *event_data)
{
    netif_event_got_ip4_t *got_ip;

    switch (event_id) {
    case EVENT_NETIF_GOT_IP4:
		got_ip = (netif_event_got_ip4_t *)event_data;
		if (got_ip->netif_if == NETIF_IF_PPP)
			BK_MODEM_LOGI("BK PPP got ip\r\n");
            if (ppp_netif_link_chg_cb) {
                ppp_netif_link_chg_cb(TKL_CELLULAR_LINK_UP);
            }
		break;
	default:
		break;
	}
	return BK_OK;
}

bk_err_t bk_modem_netif_new_ppp(void)
{
    struct netif *netif = net_get_ppp_netif_handle();
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    ppp = pppapi_pppos_create(netif, pppos_low_level_output, on_ppp_status_changed, NULL);
    BK_MODEM_LOGI("%s: PPP connection created: %p\r\n", __func__, ppp);
    if (!ppp) {
        BK_MODEM_LOGE("%s: lwIP PPP connection cannot be created\r\n", __func__);
        return BK_FAIL;
    }
    net_set_ppp_pcb_handle(ppp);
#if PPP_NOTIFY_PHASE
    ppp_set_notify_phase_callback(ppp, on_ppp_notify_phase);
#endif
    ppp_set_usepeerdns(ppp, 1);

    BK_LOG_ON_ERR(bk_event_register_cb(EVENT_MOD_NETIF, EVENT_ID_ALL, bk_modem_ppp_netif_event_cb, NULL));
    return BK_OK;
}

bk_err_t bk_modem_netif_start_ppp(void)
{
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    if (!ppp) {
        BK_MODEM_LOGE("%s, %d\r\n", __func__, __LINE__);
        return BK_FAIL;
    }
    BK_MODEM_LOGD("%s: Starting PPP connection: %p\r\n", __func__, ppp);
    bk_err_t err = pppapi_connect(ppp, 0);
    if (err != BK_OK) {
        BK_MODEM_LOGE("%s: PPP connection cannot be started\r\n", __func__);
        //TODO post connect fail
        return BK_FAIL;
    }
    return BK_OK;
}

bk_err_t bk_modem_netif_lwip_ppp_input(void *buffer, size_t len)
{
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    if (!ppp) {
        BK_MODEM_LOGE("%s, %d\r\n", __func__, __LINE__);
        return BK_FAIL;
    }
    err_t ret = pppos_input_tcpip(ppp, buffer, len);
    if (ret != ERR_OK) {
        BK_MODEM_LOGE("pppos_input_tcpip failed with %d\r\n", ret);
        return BK_FAIL;
    }
    return BK_OK;
}

bk_err_t bk_modem_netif_stop_ppp(void)
{
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    if (!ppp) {
        BK_MODEM_LOGE("%s, %d\r\n", __func__, __LINE__);
        return BK_FAIL;
    }
    BK_MODEM_LOGD("%s: Stopped PPP connection: %p\r\n", __func__, ppp);
    err_t ret = pppapi_close(ppp, 1);
    if (ret != ERR_OK) {
        BK_MODEM_LOGE("pppapi_close failed with %d\r\n", ret);
        return BK_FAIL;
    }
    return BK_OK;
}

void bk_modem_netif_destroy_ppp(void)
{
    ppp_pcb *ppp = net_get_ppp_pcb_handle();

    if (!ppp) {
        BK_MODEM_LOGE("%s, %d\r\n", __func__, __LINE__);
        return;
    }
    pppapi_free(ppp);
}

#endif

/* ------------------test ------------------------------ */


#if 1//not_yet
#include "lwip/prot/ip.h"
#include "lwip/prot/ip6.h"
#include <lwip/icmp.h>
#include "lwip/prot/icmp6.h"
#include "lwip/prot/tcp.h"
#include "lwip/prot/udp.h"
#include "lwip/prot/nd6.h"
#include "lwip/prot/dhcp.h"
#include "lwip/prot/etharp.h"

//#include "tal_log.h"
//#define DHCP_MESSAGE_TYPE   0x35
#define ETHTYPE_EAPOL 0x888e
//#define TAL_PR_DEBUG(fmt, args...) printf(fmt"\r\n",args)
#define SERVER_PORT     67
#define CLIENT_PORT     68
#define IPSTR "%d.%d.%d.%d"
#define IP2STR(a) (a & 0xFF), ((a >> 8) & 0xFF), ((a >> 16) & 0xFF), ((a >> 24) & 0xFF)
#define MACSTR "%02x:%02x:%02x:%02x:%02x:%02x"
#define MAC2STR(a) a[0], a[1], a[2], a[3], a[4], a[5] 
#define LWIP_PKT_DIRECTION_IN 0
#define LWIP_PKT_DIRECTION_OUT 1
typedef struct ty_arp_payload_ {
	unsigned char ar_sha[6];    /* sender hardware address      */
	unsigned char ar_sip[4];           /* sender IP address            */
	unsigned char ar_tha[6];    /* target hardware address      */
	unsigned char ar_tip[4];           /* target IP address            */
} ty_arp_payload_t;
static char s_buf[1024] = {0};
#define FF_TMP_SPRINTF(fmt, arg...) do { \
    rc = sprintf(p, fmt, ##arg);   \
    if (rc < 0) { *p = '\0'; goto done; } \
    p += rc; \
} while (0);

#define OPT_CODE 0
#define OPT_LEN 1
#define OPT_DATA 2

#define DHCP_PADDING        0x00
#define DHCP_SUBNET     0x01
#define DHCP_TIME_OFFSET    0x02
#define DHCP_ROUTER     0x03
#define DHCP_TIME_SERVER    0x04
#define DHCP_NAME_SERVER    0x05
#define DHCP_DNS_SERVER 0x06
#define DHCP_LOG_SERVER 0x07
#define DHCP_COOKIE_SERVER  0x08
#define DHCP_LPR_SERVER 0x09
#define DHCP_HOST_NAME  0x0c
#define DHCP_BOOT_SIZE      0x0d
#define DHCP_DOMAIN_NAME    0x0f
#define DHCP_SWAP_SERVER    0x10
#define DHCP_ROOT_PATH      0x11
#define DHCP_IP_TTL     0x17
#define DHCP_MTU        0x1a
#define DHCP_BROADCAST      0x1c
#define DHCP_NTP_SERVER 0x2a
#define DHCP_VENDOR_SPECIFIC 0x2b
#define DHCP_WINS_SERVER    0x2c
#define DHCP_REQUESTED_IP   0x32
#define DHCP_LEASE_TIME 0x33
#define DHCP_OPTION_OVER    0x34
#define DHCP_MESSAGE_TYPE   0x35
#define DHCP_SERVER_ID      0x36
#define DHCP_PARAM_REQ      0x37
#define DHCP_MESSAGE        0x38
#define DHCP_MAX_SIZE       0x39
#define DHCP_T1         0x3a
#define DHCP_T2         0x3b
#define DHCP_VENDOR     0x3c
#define DHCP_CLIENT_ID      0x3d
#define DHCP_SMTP       0x46
#define DHCP_POP3       0x45
#define DHCP_RELAY_AGENT_INFO	0x52	/* decimal 82 */
#define DHCP_END        0xFF


#define DHCP_PKT_OPTION_LEN   (1024)  //  (308)   /* 312 - cookie */ 

/* get an option with bounds checking (warning, not aligned). */
static unsigned char *ty_get_dhcp_option(struct dhcp_msg *pos,
								unsigned short length, int code, unsigned char *len)
{
	int i;
	unsigned char *optionptr;
	int done = 0;

	optionptr = (unsigned char *)pos->options;
	i = 0;

	while (!done) {
		if (i >= length) {
			return NULL;
		}
		if (optionptr[i + OPT_CODE] == code) {
			if (i + 1 + optionptr[i + OPT_LEN] >= length) {
				return NULL;
			}
			*len = optionptr[i + OPT_LEN];
			return (unsigned char *)(optionptr + i + 2);
		}
		switch (optionptr[i + OPT_CODE]) {
		case DHCP_PADDING:
			i++;
			break;
		case DHCP_OPTION_OVER:
		case DHCP_END:
			done = 1;
			break;
		default:
			i += optionptr[OPT_LEN + i] + 2;
		}
	}

	return NULL;
}

void tuya_ethernetif_pkt_decode(unsigned char direction,  void *netif, void *pbuf)
{
    struct eth_hdr *eh;
    struct ip_hdr *ip;
    struct udp_hdr *udp;
    struct tcp_hdr *tcp;
    struct ip6_hdr *ipv6;
    struct etharp_hdr *arp;
    unsigned short etype;
    struct icmp6_echo_hdr *icmpv6;
    struct icmp_echo_hdr *icmp;
    unsigned char *dhcp_opt;
    unsigned char dhcp_opt_len = 0;
    struct ns_header *ns_hdr;
    struct na_header *na_hdr;

    char *p;
    unsigned char *pos;
    unsigned short rc;
    unsigned short len;
    unsigned short hdrspace;

    struct netif *pnetif;
    struct pbuf *ppbuf;
    ty_arp_payload_t *arppad;
    //if (!xaa)
    //    return;

    //int is_ipv6 = 0;
    if (NULL == netif) {
        bk_printf("%s: netif is null\r\n", __func__);
        return;
    }

    if (NULL == pbuf) {
        bk_printf("%s: pbuf is null\r\n", __func__);
        return;
    }

    pnetif = (struct netif *)netif;
    ppbuf = (struct pbuf *)pbuf;

    p = s_buf;
    len = ppbuf->len; /* first packet */

    if (LWIP_PKT_DIRECTION_OUT == direction) {
        FF_TMP_SPRINTF("<%s> ", "o");
    } else if (LWIP_PKT_DIRECTION_IN == direction) {
        FF_TMP_SPRINTF("<%s> ", "i");
    } else if (5 == direction) {
        FF_TMP_SPRINTF("<%s> ", "bk_bridge_upstream_if_recv");
    } else if (3 == direction) {
        FF_TMP_SPRINTF("<%s> ", "bridgeif_input");
    } else if (4 == direction) {
        FF_TMP_SPRINTF("<%s> ", "bridgeif_output");
    } else if (6 == direction) {
        FF_TMP_SPRINTF("<%s> ", "bk_bridge_upstream_if_xmit");
    } else if (7 == direction) {
        FF_TMP_SPRINTF("<%s> ", "bridgeif_input7");
    } else if (8 == direction) {
        FF_TMP_SPRINTF("<%s> ", "bridgeif_input8");
    } else if (9 == direction) {
        FF_TMP_SPRINTF("<%s> ", "ethernet_input");
    }
    //FF_TMP_SPRINTF("<%s> ", (LWIP_PKT_DIRECTION_OUT == direction) ? "d" : "u");
    //FF_TMP_SPRINTF("%s ", pnetif->name);
    FF_TMP_SPRINTF("%c%c ", pnetif->name[0], pnetif->name[1]);

    pos = (unsigned char *)ppbuf->payload;
    eh = (struct eth_hdr *)pos;
    etype = eh->type;

    FF_TMP_SPRINTF(MACSTR"->"MACSTR " ", MAC2STR(eh->src.addr), MAC2STR(eh->dest.addr));
    pos += sizeof(*eh);
    hdrspace = sizeof(*eh);

    if (etype == lwip_htons(ETHTYPE_EAPOL)) {
        FF_TMP_SPRINTF("EAPOL ");
    } else if (etype == lwip_htons(ETHTYPE_IP)) {
        if (len >= (hdrspace + sizeof(*ip))) {
            goto decode_ip;
        }
    } else if (etype == lwip_htons(ETHTYPE_IPV6)) {
        if (len >= (hdrspace + sizeof(*ipv6))) {
            goto decode_ipv6;
        }
    } else if (etype == lwip_htons(ETHTYPE_ARP)) {
        if (len >= (hdrspace + sizeof(*arp))) {
            goto decode_arp;
        }
    } else if (etype == lwip_htons(ETHTYPE_LLDP)) {
        FF_TMP_SPRINTF("LLDP ");
    } else {
        FF_TMP_SPRINTF("etype(0x%04x) ", htons(etype));
    }
    goto done;
    
decode_ip:
    ip = (struct ip_hdr *)pos;
    FF_TMP_SPRINTF(IPSTR"->"IPSTR"(%u) ttl(%u) ", IP2STR(ip->src.addr), IP2STR(ip->dest.addr), ip->_id, ip->_ttl);
    pos += sizeof(*ip);
    hdrspace += sizeof(*ip);

    switch (ip->_proto) {
    case IP_PROTO_ICMP:
        if (len >= (hdrspace + sizeof(*icmp))) {
            goto decode_icmp;
        }
        break;

    case IP_PROTO_TCP:
        if (len >= (hdrspace + sizeof(*tcp))) {
            goto decode_tcp;
        }
        break;

    case IP_PROTO_UDP:
        if (len >= (hdrspace += sizeof(*udp))) {
            goto decode_udp;
        }
        break;

    default:
        FF_TMP_SPRINTF("proto(%d) ", ip->_proto);
    }

    goto done;

decode_ipv6:
    //is_ipv6 = 1;
    ipv6 = (struct ip6_hdr *)pos;
    FF_TMP_SPRINTF("%04x.%04x.%04x.%04x->%04x.%04x.%04x.%04x ttl(%d) ",
        ipv6->src.addr[0], ipv6->src.addr[1], ipv6->src.addr[2], ipv6->src.addr[3],
        ipv6->dest.addr[0], ipv6->dest.addr[1], ipv6->dest.addr[2], ipv6->dest.addr[3], ipv6->_hoplim);
    pos += sizeof(*ipv6);
    hdrspace += sizeof(*ipv6);

    switch (ipv6->_nexth) {
        case IP6_NEXTH_ICMP6:
            if (len >= (hdrspace + sizeof(*icmpv6))) {
                goto decode_icmpv6;
            }
            break;

        case IP6_NEXTH_TCP:
            if (len >= (hdrspace + sizeof(*tcp))) {
                goto decode_tcp;
            }
            break;

        case IP6_NEXTH_UDP:
            if (len >= (hdrspace += sizeof(*udp))) {
                goto decode_udp;
            }
            break;

        default:
            FF_TMP_SPRINTF("proto(%d) ", ipv6->_nexth);
    }

    goto done;


decode_icmpv6:
    icmpv6 = (struct icmp6_echo_hdr *)pos;
    FF_TMP_SPRINTF("type(%d) icmpv6", icmpv6->type);
    switch(icmpv6->type) {
    case ICMP6_TYPE_EREQ:
        FF_TMP_SPRINTF("-echo-reply(%d/%d/%d) ", ntohs(icmpv6->id), ntohs(icmpv6->seqno), icmpv6->code);
        break;
    case ICMP6_TYPE_EREP:
        FF_TMP_SPRINTF("-echo-req(%d/%d/%d) ", ntohs(icmpv6->id), ntohs(icmpv6->seqno), icmpv6->code);
        break;
    case ICMP6_TYPE_PTB:
         FF_TMP_SPRINTF("-pkt-toobig ");
         break;
    case ICMP6_TYPE_DUR:
         FF_TMP_SPRINTF("-dest-unreach(%d/%d) ", icmpv6->code, icmpv6->id);
         break;
    case ICMP6_TYPE_TE:
         FF_TMP_SPRINTF("-time-exceed(%d/%d) ", icmpv6->code, icmpv6->id);
         break;
    case ICMP6_TYPE_PP:
         FF_TMP_SPRINTF("-paramprob(%d/%d) ", icmpv6->code, icmpv6->id);
         break;
    case ICMP6_TYPE_MRA:
         FF_TMP_SPRINTF("-multicast-router-advertisement ");
         na_hdr = (struct na_header *)pos;
         FF_TMP_SPRINTF("target_address %04x:%04x:%04x:%04x ",
            na_hdr->target_address.addr[0], na_hdr->target_address.addr[1],
            na_hdr->target_address.addr[2], na_hdr->target_address.addr[3]);
         break;
    case ICMP6_TYPE_MRS:
         FF_TMP_SPRINTF("-multicast-router-solicitation ");
         ns_hdr = (struct ns_header *)pos;
         FF_TMP_SPRINTF("target_address %04x:%04x:%04x:%04x ",
            ns_hdr->target_address.addr[0], ns_hdr->target_address.addr[1],
            ns_hdr->target_address.addr[2], ns_hdr->target_address.addr[3]);
         break;
    case ICMP6_TYPE_RS:
         FF_TMP_SPRINTF("-router-solicitation ");
         ns_hdr = (struct ns_header *)pos;
         FF_TMP_SPRINTF("target_address %04x:%04x:%04x:%04x ",
            ns_hdr->target_address.addr[0], ns_hdr->target_address.addr[1],
            ns_hdr->target_address.addr[2], ns_hdr->target_address.addr[3]);
         break;
    case ICMP6_TYPE_RA:
         FF_TMP_SPRINTF("-router-advertisement ");
         na_hdr = (struct na_header *)pos;
         FF_TMP_SPRINTF("target_address %04x:%04x:%04x:%04x ",
            na_hdr->target_address.addr[0], na_hdr->target_address.addr[1],
            na_hdr->target_address.addr[2], na_hdr->target_address.addr[3]);
        break;
    case ICMP6_TYPE_NS:
         FF_TMP_SPRINTF("-neighbour-solicitation ");
         ns_hdr = (struct ns_header *)pos;
         FF_TMP_SPRINTF("target_address %04x:%04x:%04x:%04x ",
            ns_hdr->target_address.addr[0], ns_hdr->target_address.addr[1],
            ns_hdr->target_address.addr[2], ns_hdr->target_address.addr[3]);
         break;
    case ICMP6_TYPE_NA:
         FF_TMP_SPRINTF("-neighbour-advertisement ");
         na_hdr = (struct na_header *)pos;
         FF_TMP_SPRINTF("target_address %04x:%04x:%04x:%04x ",
            na_hdr->target_address.addr[0], na_hdr->target_address.addr[1],
            na_hdr->target_address.addr[2], na_hdr->target_address.addr[3]);
         break;
    case ICMP6_TYPE_RD:
        FF_TMP_SPRINTF("-redirect ");
         break;
    case ICMP6_TYPE_MLQ:
        FF_TMP_SPRINTF("-MLD-query ");
        break;
    case ICMP6_TYPE_MLR:
         FF_TMP_SPRINTF("-MLD-report ");
         break;
    default:
        FF_TMP_SPRINTF("-type(%d) ", icmpv6->type);
    }

    goto done;

decode_icmp:
    icmp = (struct icmp_echo_hdr*)pos;
    FF_TMP_SPRINTF("icmp");
    pos += sizeof(*icmp);
    hdrspace += sizeof(*icmp);

    switch(icmp->type) {
    case ICMP_ER:
        FF_TMP_SPRINTF("-echo-reply(%d/%d) ", ntohs(icmp->id), ntohs(icmp->seqno));
        break;
    case ICMP_DUR:
        FF_TMP_SPRINTF("-dest-unrch ");
        break;
    case ICMP_SQ:
        FF_TMP_SPRINTF("-src-quench ");
        break;
    case ICMP_RD:
        FF_TMP_SPRINTF("-redirect ");
        break;
    case ICMP_ECHO:
        FF_TMP_SPRINTF("-echo-req(%d/%d) ", ntohs(icmp->id), ntohs(icmp->seqno));
        break;
    case ICMP_TE:
        FF_TMP_SPRINTF("-ttl-exced ");
        break;
    case ICMP_PP:
        FF_TMP_SPRINTF("-parm-prob ");
        break;
    case ICMP_TS:
        FF_TMP_SPRINTF("-ts-req ");
        break;
    case ICMP_TSR:
        FF_TMP_SPRINTF("-ts-rep ");
        break;
    case ICMP_IRQ:
        FF_TMP_SPRINTF("-info-req ");
        break;
    case ICMP_IR:
        FF_TMP_SPRINTF("-info-rep ");
        break;
    case ICMP_AM:
        FF_TMP_SPRINTF("-addr-req ");
        break;
    case ICMP_AMR:
        FF_TMP_SPRINTF("-addr-rep ");
        break;
    default:
        FF_TMP_SPRINTF("-type(%d) ", icmp->type);
    }

    goto done;
        
decode_tcp:
    tcp = (struct tcp_hdr*)pos;
    FF_TMP_SPRINTF("TCP %u->%u seqno(%u) ackno(%u) ", lwip_ntohs(tcp->src), lwip_ntohs(tcp->dest), lwip_ntohl(tcp->seqno), lwip_ntohl(tcp->ackno));
    pos += sizeof(*tcp);
    hdrspace += sizeof(*tcp);

    goto done;

decode_udp:
    udp = (struct udp_hdr*)pos;
    FF_TMP_SPRINTF("UDP %u->%u ", lwip_ntohs(udp->src), lwip_ntohs(udp->dest));
    pos += sizeof(*udp);
    hdrspace += sizeof(*udp);

    if (   (lwip_ntohs(udp->src) == SERVER_PORT && lwip_ntohs(udp->dest) == CLIENT_PORT)
        || (lwip_ntohs(udp->src) == CLIENT_PORT && lwip_ntohs(udp->dest) == SERVER_PORT) ) {
        if ((dhcp_opt = ty_get_dhcp_option((struct dhcp_msg *)pos, len - hdrspace, DHCP_MESSAGE_TYPE, &dhcp_opt_len))) {
            FF_TMP_SPRINTF("DHCP %s ", (*dhcp_opt) == 1 ? "Discover":
                                    (*dhcp_opt) == 2 ? "Offer":
                                    (*dhcp_opt) == 3 ? "Request":
                                    (*dhcp_opt) == 4 ? "Decline":
                                    (*dhcp_opt) == 5 ? "Ack":
                                    (*dhcp_opt) == 6 ? "Nak":
                                    (*dhcp_opt) == 7 ? "Release":
                                    (*dhcp_opt) == 8 ? "Inform":
                                                       "Unknown" );
        }
    }
    goto done;

decode_arp:
    arp = (struct etharp_hdr*)pos;
    pos += sizeof(*arp);
    hdrspace += sizeof(*arp);
 
    switch(lwip_ntohs(arp->opcode)) {
    case ARP_REQUEST:
        FF_TMP_SPRINTF("arp-request ");
        break;
    case ARP_REPLY:
        FF_TMP_SPRINTF("arp-reply ");
        break;
        
    default:
        FF_TMP_SPRINTF("arp opcode(%u) ", lwip_ntohs(arp->opcode));
        goto done;
    }

    arppad = (ty_arp_payload_t*)pos;
    pos += sizeof(*arppad);
    hdrspace += sizeof(*arppad);
    //TAL_PR_ERR("len %d hdrspace %d", len, hdrspace);
    FF_TMP_SPRINTF(MACSTR" -> "MACSTR " ", MAC2STR(arppad->ar_sha), MAC2STR(arppad->ar_tha));
    
    //FF_TMP_SPRINTF("0x%x("MACSTR")->0x%x("MACSTR") ", *(unsigned int*)(arppad->ar_sip), 
    //   MAC2STR(arppad->ar_sha), *(unsigned int*)(arppad->ar_tip), MAC2STR(arppad->ar_tha));

    goto done;

done:
    //if (is_ipv6)
    //    TAL_PR_ERR("%s len(%d) ll(%x) globe(%x)\r\n", s_buf, ppbuf->tot_len, pnetif->ip6_addr_state[0], pnetif->ip6_addr_state[1]);
    bk_printf("%s len(%d)\r\n", s_buf, ppbuf->tot_len);
}
#endif

