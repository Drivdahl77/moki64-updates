/* lwIP settings for MOKI 64 (0.20.0).
 *
 * MOKI 64 has no threads and no interrupts for the network card, so lwIP runs
 * "NO_SYS": the raw (callback) API only, driven by net::poll(), which takes
 * received frames from the card and runs lwIP's timers. IPv4 only for now.
 */
#ifndef MOKI_LWIPOPTS_H
#define MOKI_LWIPOPTS_H

#define NO_SYS                      1
#define SYS_LIGHTWEIGHT_PROT        0
#define LWIP_NETCONN                0
#define LWIP_SOCKET                 0
#define LWIP_TIMERS                 1

/* memory: a 512 KiB heap and pools, all static (no malloc) */
#define MEM_LIBC_MALLOC             0
#define MEMP_MEM_MALLOC             0
#define MEM_ALIGNMENT               8
#define MEM_SIZE                    (512 * 1024)
#define MEMP_NUM_PBUF               64
#define MEMP_NUM_RAW_PCB            4
#define MEMP_NUM_UDP_PCB            8
#define MEMP_NUM_TCP_PCB            72          /* 0.22.0: the network scanner knocks on 48 ports at once */
#define MEMP_NUM_TCP_PCB_LISTEN     4
#define MEMP_NUM_TCP_SEG            256
#define MEMP_NUM_SYS_TIMEOUT        (LWIP_NUM_SYS_TIMEOUT_INTERNAL + 4)
#define PBUF_POOL_SIZE              128
#define PBUF_POOL_BUFSIZE           LWIP_MEM_ALIGN_SIZE(TCP_MSS + 40 + PBUF_LINK_ENCAPSULATION_HLEN + PBUF_LINK_HLEN)

/* protocols */
#define LWIP_IPV4                   1
#define LWIP_IPV6                   0
#define LWIP_ARP                    1
#define ARP_TABLE_SIZE              64          /* 0.22.0: a whole home network on one cable */
#define ARP_QUEUEING                1
#define MEMP_NUM_ARP_QUEUE          160
#define ARP_QUEUE_LEN               16          /* packets kept while an address is being asked for */
#define ETHARP_SUPPORT_STATIC_ENTRIES 0
#define LWIP_ETHERNET               1
#define LWIP_ICMP                   1
#define LWIP_RAW                    1
#define LWIP_UDP                    1
#define LWIP_TCP                    1
#define LWIP_DHCP                   1
#define LWIP_DHCP_DOES_ACD_CHECK    0
#define LWIP_ACD                    0
#define LWIP_AUTOIP                 0
#define LWIP_IGMP                   0
#define LWIP_DNS                    1
#define DNS_TABLE_SIZE              8
#define DNS_MAX_NAME_LENGTH         255
#define DNS_MAX_SERVERS             2
#define LWIP_DHCP_GET_NTP_SRV       0
#define IP_REASSEMBLY               1
#define IP_FRAG                     1
#define LWIP_NETIF_HOSTNAME         1
#define LWIP_NETIF_STATUS_CALLBACK  1
#define LWIP_NETIF_LINK_CALLBACK    1
#define LWIP_BROADCAST_PING         0

/* TCP: a window of 32 full segments for reasonably quick downloads */
#define TCP_MSS                     1460
#define TCP_WND                     (32 * TCP_MSS)
#define TCP_SND_BUF                 (48 * TCP_MSS)   /* 0.66.6: was 16; a whole 64 KB SMB write now fits at once (saving to Z:) */
#define TCP_SND_QUEUELEN            ((4 * (TCP_SND_BUF) + (TCP_MSS - 1)) / (TCP_MSS))
#define TCP_QUEUE_OOSEQ             1
#define LWIP_TCP_SACK_OUT           1            /* 0.103.0: tell the other side exactly which pieces are missing */
/* 0.103.0: lwIP looks at its clock only twice a second, so a lost piece of ours was sent again after 1 to 1.5 seconds: a video in the Dell Browser stood
 * still that long whenever MOKI's question for the next picture got lost. Ten times a second makes it 0.2 to 0.3 seconds, as on Linux. */
#define TCP_TMR_INTERVAL            50
#define LWIP_WND_SCALE              1
#define TCP_RCV_SCALE               2
#define LWIP_TCP_KEEPALIVE          1
#define LWIP_ALTCP                  0

/* checksums are computed in software (the card's offload is not used) */
#define CHECKSUM_GEN_IP             1
#define CHECKSUM_GEN_UDP            1
#define CHECKSUM_GEN_TCP            1
#define CHECKSUM_GEN_ICMP           1
#define CHECKSUM_CHECK_IP           1
#define CHECKSUM_CHECK_UDP          1
#define CHECKSUM_CHECK_TCP          1
#define CHECKSUM_CHECK_ICMP         1

/* no statistics or debug output in the kernel */
#define LWIP_STATS                  0
#define LWIP_STATS_DISPLAY          0
#define LWIP_DEBUG                  0
#define LWIP_PERF                   0

/* random numbers (TCP sequence numbers, DNS ids, DHCP transaction ids) */
#define LWIP_RAND()                 ((u32_t)moki_lwip_rand())
#define LWIP_DNS_SECURE             (LWIP_DNS_SECURE_RAND_XID | LWIP_DNS_SECURE_NO_MULTIPLE_OUTSTANDING | LWIP_DNS_SECURE_RAND_SRC_PORT)

#ifdef __cplusplus
extern "C" {
#endif
unsigned int moki_lwip_rand(void);
#ifdef __cplusplus
}
#endif

#endif
