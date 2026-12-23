// NEXUSWAVE-FIRMWARE - see network.hpp. Not yet run on a board.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// The node is found by the name it gives to the DHCP server (its node_id); it announces itself no other way.

#include "network.hpp"

#include <atomic>

#include "board_p4_eth.hpp"
#include "esp_eth.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"

namespace nexuswave::esp {
namespace {

constexpr const char* kTag = "nexuswave-net";

std::atomic<std::uint32_t> g_address{0};  // as lwIP keeps it: the first number in the lowest byte

void on_got_ip(void*, esp_event_base_t, int32_t, void* data) {
    const auto* event = static_cast<const ip_event_got_ip_t*>(data);
    g_address = event->ip_info.ip.addr;
    ESP_LOGI(kTag, "address " IPSTR ", gateway " IPSTR, IP2STR(&event->ip_info.ip), IP2STR(&event->ip_info.gw));
}

void on_eth_event(void*, esp_event_base_t, int32_t id, void*) {
    if (id == ETHERNET_EVENT_CONNECTED) ESP_LOGI(kTag, "link up");
    if (id == ETHERNET_EVENT_DISCONNECTED) {
        g_address = 0;
        ESP_LOGW(kTag, "link down");
    }
}

// A fixed address replaces DHCP. When it cannot be set, the node asks by DHCP as before.
void apply_plan(esp_netif_t* netif, const NetPlan& plan) {
    if (plan.dhcp) return;
    const esp_err_t stopped = esp_netif_dhcpc_stop(netif);
    if (stopped != ESP_OK && stopped != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) return;
    esp_netif_ip_info_t info = {};
    info.ip.addr = esp_netif_htonl(plan.address);
    info.netmask.addr = esp_netif_htonl(plan.netmask);
    info.gw.addr = esp_netif_htonl(plan.gateway);
    if (esp_netif_set_ip_info(netif, &info) != ESP_OK) {
        ESP_LOGE(kTag, "the fixed address could not be set: asking by DHCP");
        esp_netif_dhcpc_start(netif);
        return;
    }
    if (plan.dns != 0) {
        esp_netif_dns_info_t dns = {};
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        dns.ip.u_addr.ip4.addr = esp_netif_htonl(plan.dns);
        esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns);
    }
}

esp_eth_handle_t create_driver() {
    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_esp32_emac_config_t emac = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    emac.smi_gpio.mdc_num = board::kEthMdc;
    emac.smi_gpio.mdio_num = board::kEthMdio;
    emac.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
    emac.clock_config.rmii.clock_gpio = static_cast<emac_rmii_clock_gpio_t>(board::kEthRefClock);
    emac.emac_dataif_gpio.rmii.tx_en_num = board::kEthTxEnable;
    emac.emac_dataif_gpio.rmii.txd0_num = board::kEthTxd0;
    emac.emac_dataif_gpio.rmii.txd1_num = board::kEthTxd1;
    emac.emac_dataif_gpio.rmii.crs_dv_num = board::kEthCrsDv;
    emac.emac_dataif_gpio.rmii.rxd0_num = board::kEthRxd0;
    emac.emac_dataif_gpio.rmii.rxd1_num = board::kEthRxd1;
    esp_eth_mac_t* mac = esp_eth_mac_new_esp32(&emac, &mac_config);
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = board::kEthPhyAddress;
    phy_config.reset_gpio_num = board::kEthPhyReset;
    esp_eth_phy_t* phy = esp_eth_phy_new_ip101(&phy_config);
    if (mac == nullptr || phy == nullptr) return nullptr;
    const esp_eth_config_t config = ETH_DEFAULT_CONFIG(mac, phy);
    esp_eth_handle_t handle = nullptr;
    return esp_eth_driver_install(&config, &handle) == ESP_OK ? handle : nullptr;
}

}  // namespace

bool start_network(const Settings& settings) {
    if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK) return false;
    const esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t* netif = esp_netif_new(&netif_config);
    esp_eth_handle_t driver = create_driver();
    if (netif == nullptr || driver == nullptr) {
        ESP_LOGE(kTag, "the Ethernet driver could not be started");
        return false;
    }
    if (esp_netif_attach(netif, esp_eth_new_netif_glue(driver)) != ESP_OK) return false;
    esp_netif_set_hostname(netif, settings.node_id.c_str());
    apply_plan(netif, net_plan(settings));
    esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, on_eth_event, nullptr);
    esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, on_got_ip, nullptr);
    return esp_eth_start(driver) == ESP_OK;
}

bool network_has_address() { return g_address != 0; }

std::string network_address() {
    const std::uint32_t address = g_address;
    if (address == 0) return {};
    return std::to_string(address & 0xff) + "." + std::to_string((address >> 8) & 0xff) + "." + std::to_string((address >> 16) & 0xff) +
           "." + std::to_string(address >> 24);
}

}  // namespace nexuswave::esp
