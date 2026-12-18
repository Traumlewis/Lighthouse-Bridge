#pragma once
// One worker, one active GAP operation. Callbacks touch only static data.
// Publish a terminal event last so the next attempt cannot race cleanup.
namespace radioLink {
constexpr int connecting = -1;
constexpr int connected = 0;
static std::atomic<int> state{BLE_HS_ENOTCONN};
static std::atomic<int> encryption{-1};
static std::atomic<uint16_t> handle{BLE_HS_CONN_HANDLE_NONE};

static int event(ble_gap_event* e, void*) {
  switch (e->type) {
    case BLE_GAP_EVENT_CONNECT:
      if (!e->connect.status) handle.store(e->connect.conn_handle);
      state.store(e->connect.status);
      break;
    case BLE_GAP_EVENT_DISCONNECT:
      handle.store(BLE_HS_CONN_HANDLE_NONE);
      state.store(e->disconnect.reason ? e->disconnect.reason : BLE_HS_ENOTCONN);
      break;
    case BLE_GAP_EVENT_ENC_CHANGE:
      encryption.store(e->enc_change.status);
      break;
  }
  return 0;
}
static bool active() { return state.load() <= connected; }
static void closeLink() {
  if (state.load() == connecting) ble_gap_conn_cancel();
  else if (state.load() == connected) ble_gap_terminate(handle.load(), BLE_ERR_REM_USER_CONN_TERM);
}
extern "C" int lh_gap_start(const uint8_t* bytes, uint8_t type, uint32_t timeout) {
  if (active()) return BLE_HS_EBUSY;
  uint8_t own = 0;
  int rc = ble_hs_id_infer_auto(0,&own);
  if (rc) return rc;
  ble_addr_t peer{};
  peer.type = type;
  memcpy(peer.val,bytes,6);
  ble_gap_conn_params params{16,16,BLE_GAP_INITIAL_CONN_ITVL_MIN,BLE_GAP_INITIAL_CONN_ITVL_MAX,
      BLE_GAP_INITIAL_CONN_LATENCY,BLE_GAP_INITIAL_SUPERVISION_TIMEOUT,
      BLE_GAP_INITIAL_CONN_MIN_CE_LEN,BLE_GAP_INITIAL_CONN_MAX_CE_LEN};
  state.store(connecting);
  rc = ble_gap_connect(own,&peer,timeout,&params,event,nullptr);
  if (rc) { state.store(rc); return rc; }
  return 0;
}
extern "C" int lh_gap_state() { return state.load(); }
extern "C" void lh_gap_cancel() { closeLink(); }
extern "C" uint32_t lh_gap_mtu() {
  const auto conn = handle.load();
  ble_gap_conn_desc desc{};
  const uint32_t interval = ble_gap_conn_find(conn,&desc) ? BLE_GAP_INITIAL_CONN_ITVL_MAX : desc.conn_itvl;
  // Match the previous seven-event connection establishment guard.
  ble_gattc_exchange_mtu(conn,nullptr,nullptr);
  return interval;
}
extern "C" bool lh_gap_security_start() {
  encryption.store(-1);
  return state.load()==connected && !ble_gap_security_initiate(handle.load());
}
extern "C" int lh_gap_security_state() {
  return encryption.load();
}
}
static_assert(BLE_HS_HCI_ERR(BLE_ERR_CONN_ESTABLISHMENT)==574 && BLE_HS_EINVAL==3,"Rust link errors");
static_assert(BLE_HS_ETIMEOUT==13 && BLE_HS_ATT_ERR(BLE_ATT_ERR_ATTR_NOT_LONG)==0x10b &&
              BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_AUTHEN)==0x105 &&
              BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_AUTHOR)==0x108 &&
              BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_ENC)==0x10f,"Rust ATT status mapping");

extern "C" void lh_link_cleanup(void (*)());
