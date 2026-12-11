extern crate std;
#[path = "case_read_test.rs"]
mod case_read_test;
use super::*;
use core::sync::atomic::{AtomicU32, Ordering};
use rs_matter::dm::{
    clusters::desc::{ClusterHandler as _, DescHandler},
    Metadata,
};
static WRITES: AtomicU32 = AtomicU32::new(0);
static LOCK_DEPTH: AtomicU32 = AtomicU32::new(0);
static TRACE: std::sync::Mutex<std::vec::Vec<std::string::String>> = std::sync::Mutex::new(std::vec::Vec::new());
static WINDOW_STATES: std::sync::Mutex<std::vec::Vec<bool>> = std::sync::Mutex::new(std::vec::Vec::new());
static PATHS: std::sync::Mutex<std::vec::Vec<[u32; 4]>> = std::sync::Mutex::new(std::vec::Vec::new());
static ENDPOINTS: std::sync::Mutex<std::vec::Vec<u32>> = std::sync::Mutex::new(std::vec::Vec::new());
#[no_mangle]
extern "C" fn lh_rs_trace_path(operation: u32, endpoint: u32, cluster: u32, leaf: u32) {
    assert_eq!(LOCK_DEPTH.load(Ordering::SeqCst), 0);
    PATHS.lock().unwrap().push([operation, endpoint, cluster, leaf]);
}
#[no_mangle]
extern "C" fn lh_rs_trace_endpoint(endpoint: u32) {
    assert_eq!(LOCK_DEPTH.load(Ordering::SeqCst), 0);
    ENDPOINTS.lock().unwrap().push(endpoint);
}
#[no_mangle]
unsafe extern "C" fn lh_rs_trace(_: u32, event: *const u8, event_len: usize, error: *const u8, error_len: usize) {
    assert_eq!(LOCK_DEPTH.load(Ordering::SeqCst), 0, "serial must be outside stack/queue locks");
    let event = core::str::from_utf8(core::slice::from_raw_parts(event, event_len)).unwrap();
    let error = core::str::from_utf8(core::slice::from_raw_parts(error, error_len)).unwrap();
    TRACE.lock().unwrap().push(std::format!("{event}:{error}"));
}
#[no_mangle]
extern "C" fn lh_rs_trace_state(_: u32, _: u32, _: u32, _: bool, open: bool) {
    assert_eq!(LOCK_DEPTH.load(Ordering::SeqCst), 0);
    WINDOW_STATES.lock().unwrap().push(open);
}
#[no_mangle]
extern "C" fn lh_rs_lock() -> u32 {
    LOCK_DEPTH.fetch_add(1, Ordering::SeqCst);
    0
}
#[no_mangle]
extern "C" fn lh_rs_unlock(_: u32) { LOCK_DEPTH.fetch_sub(1, Ordering::SeqCst); }
#[no_mangle]
extern "C" fn lh_rs_time() -> u64 {
    CLOCK_US.load(Ordering::SeqCst)
}
#[no_mangle]
unsafe extern "C" fn lh_rs_random(out: *mut u8, size: usize) {
    core::ptr::write_bytes(out, 42, size);
}
#[no_mangle]
extern "C" fn lh_rs_generation(_: u16) -> u32 {
    0
}
#[no_mangle]
extern "C" fn lh_rs_observed(_: u16) -> u32 {
    2
}
#[no_mangle]
extern "C" fn lh_queue_power(_: u16, _: u32) -> bool {
    WRITES.fetch_add(1, Ordering::SeqCst);
    true
}
#[no_mangle]
extern "C" fn lh_rs_fault() {
    panic!("unexpected runtime panic")
}
fn configuration() -> Config {
    let mut cfg = Config {
        passcode: 20202021,
        discriminator: 3840,
        count: 16,
        stations: [Station {
            endpoint: 0,
            name: [0; 41],
            unique: [0; 40],
        }; 16],
        serial: [0; 33],
    };
    cfg.serial[..9].copy_from_slice(b"synthetic");
    for (i, s) in cfg.stations.iter_mut().enumerate() {
        s.endpoint = if i == 0 { 1 } else { (i + 2) as u16 };
        s.name[..4].copy_from_slice(b"Lamp");
        s.unique[..4].copy_from_slice(b"test");
    }
    cfg
}
fn sdk_descriptor_read_path(model: &impl Metadata, wanted: Option<u16>) -> std::vec::Vec<Result<u16, rs_matter::im::AttrStatus>> {
    use rs_matter::acl::{Accessor, AccessorSubjects, AuthMode};
    use rs_matter::im::{expand_read, AttrPath, ReadReq, ReportDataReq};
    use rs_matter::tlv::{get_root_node_struct, TLVTag, TLVWrite, ToTLV};
    use rs_matter::utils::storage::WriteBuf;
    let ids = model.access(|node| node.endpoints.iter().map(|ep| ep.id).collect::<std::vec::Vec<_>>());
    let matter = Matter::new(&TEST_DEV_DET,
        DevCommData::Passcode(BasicCommData {
            password: Spake2pVerifierPassword::from(20202021u32.to_le_bytes()), discriminator: 3840,
        }), &TEST_DEV_ATT, 0);
    let accessor = Accessor::new(0, false, AccessorSubjects::new(0), Some(AuthMode::Pase), &matter);
    // Use the real SDK request parser and resumable path expander. Merely
    // checking Model::index or Node::endpoint bypasses its binary-search cursor.
        let mut bytes = [0; 128];
        let mut writer = WriteBuf::new(&mut bytes);
        writer.start_struct(&TLVTag::Anonymous).unwrap();
        writer.start_array(&TLVTag::Context(0)).unwrap();
        AttrPath { endpoint: wanted, cluster: Some(0x1d), attr: Some(0), ..Default::default() }
            .to_tlv(&TLVTag::Anonymous, &mut writer).unwrap();
        writer.end_container().unwrap();
        writer.bool(&TLVTag::Context(3), false).unwrap();
        writer.end_container().unwrap();
        let req = ReadReq::new(get_root_node_struct(writer.as_slice()).unwrap());
        let report = ReportDataReq::Read(&req);
        expand_read(model, &report, &accessor, |_, _, _| true).unwrap()
            .take(ids.len() + 2).map(|item| item.unwrap().map(|attr| attr.endpoint_id))
            .collect::<std::vec::Vec<_>>()
}
fn sdk_descriptor_read_paths(model: &impl Metadata) {
    let ids = model.access(|node| node.endpoints.iter().map(|ep| ep.id).collect::<std::vec::Vec<_>>());
    for wanted in ids.iter().copied().map(Some).chain(core::iter::once(None)) {
        let result = sdk_descriptor_read_path(model, wanted);
        let expected = match wanted { Some(id) => std::vec![Ok(id)], None => ids.iter().copied().map(Ok).collect() };
        assert_eq!(result, expected, "every configured Descriptor path must expand exactly once");
    }
}
#[test]
fn actual_rs_model_preserves_sparse_ids_and_never_writes_on_startup() {
    unsafe {
        CONFIG = Some(configuration());
    }
    let model = model::Model::new(&mut platform::Random);
    model.access(|node| {
        assert_eq!(node.endpoints.len(), 18);
        assert_eq!(node.endpoints[0].id, 0);
        assert_eq!(node.endpoints[1].id, 1);
        assert_eq!(node.endpoints[2].id, 2);
        assert_eq!(node.endpoints[17].id, 17);
        assert!(node
            .endpoints
            .iter()
            .all(|e| e.clusters.iter().any(|c| c.id == DescHandler::CLUSTER.id)));
    });
    sdk_descriptor_read_paths(&model);
    model.access(|node| {
        let mut legacy = node.endpoints.to_vec();
        legacy.swap(1,2); // The old production order: root, aggregator, first station.
        let legacy = rs_matter::dm::Node::new(&legacy);
        if cfg!(debug_assertions) {
            let failure = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                sdk_descriptor_read_path(&legacy, None);
            })).expect_err("legacy metadata must fail the SDK sorted-node assertion");
            let message = failure.downcast_ref::<std::string::String>().map(|s| s.as_str())
                .or_else(|| failure.downcast_ref::<&str>().copied()).unwrap_or("");
            assert!(message.contains("must be sorted ascending"));
        } else {
            let broken = sdk_descriptor_read_path(&legacy, None);
            let expected = node.endpoints.iter().filter(|ep| ep.id != 1).map(|ep| Ok(ep.id)).collect::<std::vec::Vec<_>>();
            assert_eq!(broken, expected, "legacy release metadata silently omits endpoint 1");
        }
    });
    assert_eq!(WRITES.load(Ordering::SeqCst), 0);
    // Reproduce a registry whose former endpoint 1 has been retired.
    let mut cfg = configuration();
    cfg.count = 4;
    for i in 0..4 {
        cfg.stations[i].endpoint = 7 + i as u16;
    }
    unsafe {
        CONFIG = Some(cfg);
    }
    let sparse = model::Model::new(&mut platform::Random);
    sparse.access(|node| {
        assert_eq!(
            node.endpoints
                .iter()
                .map(|e| e.id)
                .collect::<std::vec::Vec<_>>(),
            [0, 1, 2, 7, 8, 9, 10]
        )
    });
    sdk_descriptor_read_paths(&sparse);
    let mut cfg = configuration();
    cfg.count = 4;
    for (entry, id) in cfg.stations.iter_mut().zip([10, 1, 7, 3]) { entry.endpoint = id; }
    unsafe { CONFIG = Some(cfg); }
    let shuffled = model::Model::new(&mut platform::Random);
    shuffled.access(|node| assert_eq!(node.endpoints.iter().map(|ep| ep.id).collect::<std::vec::Vec<_>>(), [0,1,2,3,7,10]));
    sdk_descriptor_read_paths(&shuffled);
    unsafe {
        (&mut *core::ptr::addr_of_mut!(CONFIG))
            .as_mut()
            .unwrap()
            .count = 0;
    }
    let empty = model::Model::new(&mut platform::Random);
    empty.access(|node| assert_eq!(node.endpoints.len(), 3));
    sdk_descriptor_read_paths(&empty);
    assert_eq!(WRITES.load(Ordering::SeqCst), 0);
    drop((model, sparse, shuffled, empty));
    let cfg = configuration();
    unsafe {
        assert!(lh_rs_begin(&cfg));
    }
    for _ in 0..20 {
        poll_runtime();
    }
    assert!(lh_rs_arena_used() > 0);
    assert_eq!(*ENDPOINTS.lock().unwrap(), (0..18).collect::<std::vec::Vec<u32>>(),
        "startup diagnostics must list the actual sorted node metadata once");
    assert!(lh_rs_arena_used() + 1024 <= lh_rs_arena_bytes());
    // Retain protocol minima while freeing reservations, rather than limiting peers.
    assert!(rs_matter::fabric::MAX_FABRICS >= 5);
    assert!(rs_matter::session::MAX_SESSIONS >= 3 * rs_matter::fabric::MAX_FABRICS);
    assert!(rs_matter::transport::session::MAX_EXCHANGES >= 5);
    let mut code = [0; 12];
    let mut paired = false;
    let mut open = false;
    unsafe {
        assert!(lh_rs_info(
            code.as_mut_ptr(),
            code.len(),
            &mut paired,
            &mut open
        ));
    }
    assert!(!paired && !open);
    assert_eq!(
        code[0], 0,
        "startup cannot advertise pairing before the BLE worker is released"
    );
    unsafe {
        assert!(lh_rs_open());
    }
    unsafe {
        assert!(lh_rs_info(
            code.as_mut_ptr(),
            code.len(),
            &mut paired,
            &mut open
        ));
    }
    assert_eq!(
        code[0], 0,
        "pending renewal must hide the old code immediately"
    );
    for _ in 0..20 {
        poll_runtime();
    }
    unsafe {
        assert!(lh_rs_info(
            code.as_mut_ptr(),
            code.len(),
            &mut paired,
            &mut open
        ));
    }
    assert!(!paired && open);
    assert_eq!(WINDOW_STATES.lock().unwrap().last(), Some(&true));
    if log::STATIC_MAX_LEVEL >= log::LevelFilter::Info {
        assert!(TRACE.lock().unwrap().iter().any(|line| line == "basic_window_opened:none"),
            "real SDK events must reach the safe logger through runtime polling");
    }
    mdns_receive_checks();
    assert_ne!(platform::text(&code), "34970112332");
    CLOCK_US.fetch_add(901000000, Ordering::SeqCst);
    for _ in 0..20 {
        poll_runtime();
    }
    unsafe {
        assert!(lh_rs_info(
            code.as_mut_ptr(),
            code.len(),
            &mut paired,
            &mut open
        ));
    }
    assert!(
        !open && code[0] == 0,
        "expired window must not expose its code"
    );
    assert_eq!(WINDOW_STATES.lock().unwrap().last(), Some(&false));
    assert!(!NVS.lock().unwrap().is_empty());
    assert_eq!(
        WRITES.load(Ordering::SeqCst),
        0,
        "real startup/window renewal cannot send power"
    );
    udp_backpressure_checks();
    let before = TRACE.lock().unwrap().len();
    log::error!(target: "rs_matter_respond", "Responder: Abandoned because of error {:?}; private=synthetic-secret", Error::from(rs_matter::error::ErrorCode::NoSpace));
    diagnostics::drain();
    assert_eq!(&TRACE.lock().unwrap()[before..], &["exchange_abandoned:NoSpace"]);
    let before = TRACE.lock().unwrap().len();
    for _ in 0..40 {
        log::error!(target: "rs_matter_sc::case", "private={} opaque-body=synthetic", "x".repeat(400));
    }
    diagnostics::drain();
    let trace = TRACE.lock().unwrap();
    assert_eq!(trace.len() - before, 33, "32 bounded entries plus explicit overflow");
    assert!(trace[before..before + 32].iter().all(|line| line == "sdk_warning_or_error:none"));
    assert_eq!(trace.last().unwrap(), "diagnostic_queue_overflow:events_dropped");
    drop(trace);
    use rs_matter::im::{AttrPath, AttrStatus, CmdPath, CmdStatus, IMStatusCode};
    let status = AttrStatus::new(AttrPath {
        node: Some(0xfeed123456789abc), endpoint: Some(7), cluster: Some(29), attr: Some(0),
        ..Default::default()
    }, IMStatusCode::UnsupportedEndpoint, None);
    log::error!(target: "rs_matter_im::invoker", "Error processing attribute read: {:?}", status);
    let command = CmdStatus::new(CmdPath::new(Some(0),Some(48),Some(6)), IMStatusCode::UnsupportedCommand, None, None);
    log::error!(target: "rs_matter_im::invoker", "Error processing command: {:?}", command);
    diagnostics::drain();
    assert_eq!(*PATHS.lock().unwrap(), [[1,7,29,0],[3,0,48,6]]);
    assert!(!TRACE.lock().unwrap().iter().any(|text| text.contains("feed123456789abc") || text.contains("183693")));
    case_read_test::check();
    #[cfg(feature = "c6-mdns-recovery")]
    mdns_recovery_checks();
}
#[test]
fn invalid_registry_or_commissioning_input_is_rejected() {
    let mut cfg = configuration();
    assert!(valid_config(&cfg));
    cfg.count = 17;
    assert!(!valid_config(&cfg));
    cfg.count = 16;
    for ep in [0, 2, 0xffff, 3] {
        cfg.stations[0].endpoint = ep;
        assert!(!valid_config(&cfg));
    }
    cfg.stations[0].endpoint = 1;
    cfg.discriminator = 4096;
    assert!(!valid_config(&cfg));
    cfg.discriminator = 3840;
    for pin in [0, 11111111, 12345678, 87654321, 100000000] {
        cfg.passcode = pin;
        assert!(!valid_config(&cfg));
    }
}
#[test]
fn manual_code_uses_the_exact_verifier_password() {
    let comm = BasicCommData {
        password: Spake2pVerifierPassword::from(20202021u32.to_le_bytes()),
        discriminator: 3840,
    };
    assert_eq!(comm.compute_pairing_code().as_str(), "34970112332");
}

// Native host shims exercise startup/persistence/window logic; no radio or flash.
static CLOCK_US: core::sync::atomic::AtomicU64 = core::sync::atomic::AtomicU64::new(0);
static NVS: std::sync::Mutex<std::collections::BTreeMap<u16, std::vec::Vec<u8>>> =
    std::sync::Mutex::new(std::collections::BTreeMap::new());
#[no_mangle]
unsafe extern "C" fn lh_rs_store(op: u32, key: u16, data: *mut u8, size: usize) -> i32 {
    let mut map = NVS.lock().unwrap();
    match op {
        0 => match map.get(&key) {
            Some(value) if value.len() <= size => {
                core::ptr::copy_nonoverlapping(value.as_ptr(), data, value.len());
                value.len() as i32
            }
            Some(_) => -2,
            None => -1,
        },
        1 => {
            map.insert(key, core::slice::from_raw_parts(data, size).to_vec());
            0
        }
        2 => {
            map.remove(&key);
            0
        }
        _ => -2,
    }
}
#[repr(C)]
struct HostNet {
    mac: [u8; 8],
    ip4: [u8; 4],
    ip6: [[u8; 16]; 4],
    count: u32,
    index: u32,
    connected: bool,
}
#[no_mangle]
unsafe extern "C" fn lh_rs_net(out: *mut HostNet) -> bool {
    let mut ip = [0; 16];
    ip[0] = 0xfe;
    ip[1] = 0x80;
    ip[15] = 1;
    *out = HostNet {
        mac: [2, 0, 0, 0, 0, 1, 0, 0],
        ip4: [192, 0, 2, 1],
        ip6: [ip, [0; 16], [0; 16], [0; 16]],
        count: 1,
        index: 1,
        connected: true,
    };
    true
}
#[cfg(feature = "c6-mdns-recovery")]
#[no_mangle]
unsafe extern "C" fn lh_rs_recovery_net(out: *mut HostNet, local: bool) -> bool {
    lh_rs_net(out);
    if local {
        (*out).ip4 = [192, 168, 4, 1];
        (*out).index = 2;
    }
    true
}
#[no_mangle]
unsafe extern "C" fn lh_rs_wifi(ssid: *mut u8, password: *mut u8) -> u32 {
    core::ptr::copy_nonoverlapping(b"test".as_ptr(), ssid, 4);
    core::ptr::copy_nonoverlapping(b"test-only".as_ptr(), password, 9);
    4 | (9 << 16)
}
#[no_mangle]
extern "C" fn lh_rs_socket(port: u16, _: *const u8, _: u32) -> i32 {
    if port == 5353 { 2 } else { 1 }
}
static UDP_TIMEOUTS: AtomicU32 = AtomicU32::new(0);
#[no_mangle]
extern "C" fn lh_rs_send_timeout() { UDP_TIMEOUTS.fetch_add(1, Ordering::SeqCst); }
static SOCKET_CLOSES: AtomicU32 = AtomicU32::new(0);
#[no_mangle]
extern "C" fn lh_rs_close(_: i32) { SOCKET_CLOSES.fetch_add(1, Ordering::SeqCst); }
static MDNS_INBOX: std::sync::Mutex<std::collections::VecDeque<std::vec::Vec<u8>>> = std::sync::Mutex::new(std::collections::VecDeque::new());
static MATTER_INBOX: std::sync::Mutex<std::collections::VecDeque<std::vec::Vec<u8>>> = std::sync::Mutex::new(std::collections::VecDeque::new());
static CLIENT_INBOX: std::sync::Mutex<std::collections::VecDeque<std::vec::Vec<u8>>> = std::sync::Mutex::new(std::collections::VecDeque::new());
static MDNS_RECEIVED: AtomicU32 = AtomicU32::new(0);
static UDP_OUTPUT: std::sync::Mutex<std::vec::Vec<(i32, std::vec::Vec<u8>)>> = std::sync::Mutex::new(std::vec::Vec::new());
#[no_mangle]
extern "C" fn lh_rs_peek(fd: i32) -> i32 {
    if (fd == 2 && !MDNS_INBOX.lock().unwrap().is_empty()) || (fd == 1 && !MATTER_INBOX.lock().unwrap().is_empty()) { 1 } else { 0 }
}
#[repr(C)]
struct HostWireAddr { ip: [u8; 16], port: u16, scope: u32 }
#[no_mangle]
unsafe extern "C" fn lh_rs_recv(fd: i32, out: *mut u8, size: usize, addr: *mut u8) -> i32 {
    let packet = match fd {
        1 => MATTER_INBOX.lock().unwrap().pop_front(),
        2 => MDNS_INBOX.lock().unwrap().pop_front(),
        _ => None,
    };
    let Some(packet) = packet else { return -1; };
    assert!(packet.len() <= size);
    core::ptr::copy_nonoverlapping(packet.as_ptr(), out, packet.len());
    let mut ip = [0; 16]; ip[15] = 1;
    core::ptr::write(addr.cast::<HostWireAddr>(), HostWireAddr { ip, port: if fd == 2 {5353} else {4242}, scope: 1 });
    if fd == 2 { MDNS_RECEIVED.fetch_add(1, Ordering::SeqCst); }
    packet.len() as i32
}
struct SendPlan {
    values: [i32; 4], len: usize, pos: usize, fallback: i32, calls: u32,
}
static SEND_PLAN: std::sync::Mutex<SendPlan> = std::sync::Mutex::new(SendPlan {
    values: [0; 4], len: 0, pos: 0, fallback: i32::MAX, calls: 0,
});
fn send_plan(values: &[i32], fallback: i32) {
    let mut plan = SEND_PLAN.lock().unwrap();
    *plan = SendPlan { values: [0; 4], len: values.len(), pos: 0, fallback, calls: 0 };
    plan.values[..values.len()].copy_from_slice(values);
}
#[no_mangle]
extern "C" fn lh_rs_send(fd: i32, data: *const u8, size: usize, _: *const u8) -> i32 {
    if fd == 2 {
        UDP_OUTPUT.lock().unwrap().push((fd, unsafe { core::slice::from_raw_parts(data,size) }.to_vec()));
    }
    let mut plan = SEND_PLAN.lock().unwrap();
    plan.calls += 1;
    let result = if plan.pos < plan.len {
        let result = plan.values[plan.pos]; plan.pos += 1; result
    } else { plan.fallback };
    let result = if result == i32::MAX { size as i32 } else { result };
    drop(plan);
    if fd == 1 && result == size as i32 {
        CLIENT_INBOX.lock().unwrap().push_back(unsafe { core::slice::from_raw_parts(data,size) }.to_vec());
    }
    result
}
#[no_mangle]
extern "C" fn lh_rs_multicast(_: i32, _: bool, _: *const u8, _: u32) -> bool {
    true
}
#[no_mangle]
unsafe extern "C" fn lh_rs_hostname(out: *mut u8, size: usize) {
    let text = b"lighthouse-test\0";
    assert!(size >= text.len());
    core::ptr::copy_nonoverlapping(text.as_ptr(), out, text.len());
}
fn poll_runtime() {
    CLOCK_US.fetch_add(100000, Ordering::SeqCst);
    assert!(unsafe { lh_rs_pump() } >= 0);
}


fn udp_backpressure_checks() {
    use core::net::{Ipv4Addr, SocketAddr};
    use rs_matter::stack::net::{NetSocket, NetStack};
    use rs_matter::transport::network::{Address, NetworkSend};
    let mut cx = Context::from_waker(Waker::noop());
    let mut bind = Box::pin(platform::Net.bind(SocketAddr::from((Ipv4Addr::UNSPECIFIED, 0)), Ipv4Addr::LOCALHOST, 1));
    let Poll::Ready(Ok(mut socket)) = bind.as_mut().poll(&mut cx) else { panic!("mock bind"); };
    let (mut sender, _, _) = socket.split();
    let address = Address::Udp(SocketAddr::from((Ipv4Addr::LOCALHOST, 5540)));
    let payload = [1, 2, 3];
    send_plan(&[-1, -1, 3], i32::MAX);
    let mut send = Box::pin(sender.send_to(&payload, address));
    assert!(send.as_mut().poll(&mut cx).is_pending());
    CLOCK_US.fetch_add(10000, Ordering::SeqCst);
    assert!(send.as_mut().poll(&mut cx).is_pending());
    CLOCK_US.fetch_add(10000, Ordering::SeqCst);
    assert!(matches!(send.as_mut().poll(&mut cx), Poll::Ready(Ok(()))));
    assert_eq!(SEND_PLAN.lock().unwrap().calls, 3);
    drop(send);
    for result in [-2, 1] { // Permanent errors and short datagrams never ACK.
        send_plan(&[result], i32::MAX);
        let mut send = Box::pin(sender.send_to(&payload, address));
        assert!(matches!(send.as_mut().poll(&mut cx), Poll::Ready(Err(_))));
        assert_eq!(SEND_PLAN.lock().unwrap().calls, 1);
    }
    send_plan(&[], -1);
    let mut send = Box::pin(sender.send_to(&payload, address));
    let mut timed_out = false;
    for _ in 0..20 {
        if let Poll::Ready(result) = send.as_mut().poll(&mut cx) {
            assert!(result.is_err()); timed_out = true; break;
        }
        CLOCK_US.fetch_add(100000, Ordering::SeqCst);
    }
    assert!(timed_out && SEND_PLAN.lock().unwrap().calls <= 17);
    assert_eq!(UDP_TIMEOUTS.load(Ordering::SeqCst), 1);
    drop(send);
    send_plan(&[-1], i32::MAX);
    let closes = SOCKET_CLOSES.load(Ordering::SeqCst);
    let mut send = Box::pin(sender.send_to(&payload, address));
    assert!(send.as_mut().poll(&mut cx).is_pending());
    drop(send); // Cancellation must leave the socket usable.
    assert_eq!(SOCKET_CLOSES.load(Ordering::SeqCst), closes);
    let mut send = Box::pin(sender.send_to(&payload, address));
    assert!(matches!(send.as_mut().poll(&mut cx), Poll::Ready(Ok(()))));
    drop(send);
    send_plan(&[], i32::MAX);
}


fn mdns_receive_checks() {
    // Leave the Matter UDP socket idle, then deliver a real DNS PTR query to
    // mDNS. Both consumers share the stack RX buffer; an idle socket must not
    // take it and block the ready mDNS socket indefinitely.
    let query = b"\x00\x00\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x08_matterc\x04_udp\x05local\x00\x00\x0c\x00\x01";
    let before = UDP_OUTPUT.lock().unwrap().len();
    MDNS_INBOX.lock().unwrap().push_back(query.to_vec());
    for _ in 0..100 { poll_runtime(); }
    assert_eq!(MDNS_RECEIVED.load(Ordering::SeqCst), 1,
               "idle Matter socket starved a ready mDNS socket of the shared RX buffer");
    let output = UDP_OUTPUT.lock().unwrap();
    assert!(output[before..].iter().any(|(_,p)| p.len()>12 && p[2]&0x80!=0 && p.windows(8).any(|s| s==b"_matterc") && p.windows(4).any(|s| s==b"CM=1")),
            "PTR query did not receive a Basic Commissioning DNS response");
}

#[cfg(feature = "c6-mdns-recovery")]
fn mdns_recovery_checks() {
    let before = SOCKET_CLOSES.load(Ordering::SeqCst);
    unsafe { lh_rs_stop() };
    assert!(SOCKET_CLOSES.load(Ordering::SeqCst) >= before + 2);
    assert_eq!(unsafe { lh_rs_pump() }, -1);
    let queries: [(&[u8], &[u8]); 2] = [
        (b"\x00\x00\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x0flighthouse-test\x05local\x00\x00\x01\x00\x01", b"lighthouse-test"),
        (b"\x00\x00\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x05_http\x04_tcp\x05local\x00\x00\x0c\x00\x01", b"_http"),
    ];
    for (local, ip) in [(true, [192, 168, 4, 1]), (false, [192, 0, 2, 1])] {
        let mut responder = core::pin::pin!(platform::run_recovery_mdns(local));
        let mut tick = |milliseconds: u64| {
            CLOCK_US.fetch_add(milliseconds * 1000, Ordering::SeqCst);
            assert!(responder.as_mut().poll(&mut Context::from_waker(Waker::noop())).is_pending());
        };
        for _ in 0..30 { tick(100); } // Drain both unsolicited announcements.
        for (query, label) in queries {
            let before = UDP_OUTPUT.lock().unwrap().len();
            MDNS_INBOX.lock().unwrap().push_back(query.to_vec());
            for _ in 0..8 { tick(100); }
            let output = UDP_OUTPUT.lock().unwrap();
            assert!(output[before..].iter().any(|(_, packet)| {
                packet.windows(label.len()).any(|part| part == label)
                    && packet.windows(ip.len()).any(|part| part == ip)
                    && !packet.windows(8).any(|part| part == b"_matterc")
            }), "HTTP recovery must answer DNS on the active interface");
        }
    }
}

// The production runtime owns singleton globals. A separate test process lets
// this exact seven-endpoint topology coexist with the maximum-capacity test.
#[test]
fn five_station_runtime_serves_encrypted_descriptor_reads() {
    const CHILD: &str = "LIGHTHOUSE_RS_FIVE_STATION_CHILD";
    if std::env::var_os(CHILD).is_none() {
        let result = std::process::Command::new(std::env::current_exe().unwrap())
            .args(["--exact", "tests::five_station_runtime_serves_encrypted_descriptor_reads", "--nocapture"])
            .env(CHILD, "1")
            .output().unwrap();
        assert!(result.status.success(), "isolated topology test failed:\n{}\n{}",
            std::string::String::from_utf8_lossy(&result.stdout),
            std::string::String::from_utf8_lossy(&result.stderr));
        return;
    }
    let mut cfg = configuration();
    cfg.count = 5; // Root 0, retained first light 1, aggregator 2, lights 3..6.
    assert!(unsafe { lh_rs_begin(&cfg) });
    for _ in 0..20 { poll_runtime(); }
    assert_eq!(*ENDPOINTS.lock().unwrap(), [0, 1, 2, 3, 4, 5, 6]);
    case_read_test::check();
}

// This is the directly observed deployed topology before the compatibility fix:
// root 0, aggregator 2, station endpoints 3..6, and no endpoint 1.
#[test]
fn missing_one_runtime_serves_alexa_aggregator_without_renumbering() {
    const CHILD: &str = "LIGHTHOUSE_RS_MISSING_ONE_CHILD";
    if std::env::var_os(CHILD).is_none() {
        for count in ["4", "16"] {
            let result = std::process::Command::new(std::env::current_exe().unwrap())
                .args(["--exact", "tests::missing_one_runtime_serves_alexa_aggregator_without_renumbering", "--nocapture"])
                .env(CHILD, count).output().unwrap();
            assert!(result.status.success(), "isolated missing-one test failed:\n{}\n{}",
                std::string::String::from_utf8_lossy(&result.stdout),
                std::string::String::from_utf8_lossy(&result.stderr));
        }
        return;
    }
    let count: u16 = std::env::var(CHILD).unwrap().parse().unwrap();
    let mut cfg = configuration(); cfg.count = count;
    for (station, endpoint) in cfg.stations.iter_mut().zip(3..19) { station.endpoint = endpoint; }
    assert!(unsafe { lh_rs_begin(&cfg) });
    for _ in 0..20 { poll_runtime(); }
    assert_eq!(*ENDPOINTS.lock().unwrap(), (0..u32::from(count) + 3).collect::<std::vec::Vec<_>>());
    case_read_test::check();
}
