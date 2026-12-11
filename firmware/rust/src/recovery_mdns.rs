//! HTTP discovery while the Matter runtime is stopped.
use super::*;
use alloc::boxed::Box;
use core::{
    future::Future,
    iter::empty,
    net::SocketAddrV4,
    pin::Pin,
    task::{Context, Poll},
};
use rs_matter::transport::network::mdns::{
    builtin::{Host, RespondMode},
    MdnsLocalService, MDNS_IPV4_BROADCAST_ADDR, MDNS_IPV6_BROADCAST_ADDR, MDNS_PORT,
};
use rs_matter::utils::futures::{select, Either};

extern "C" {
    fn lh_rs_recovery_net(info: *mut NetInfo, local: bool) -> bool;
}

type RecoveryTask = Pin<Box<dyn Future<Output = ()>>>;
static mut TASK: Option<RecoveryTask> = None;
static mut RETRY_AT: u64 = 0;

// Called only by the foreground task, after the Matter sockets are closed.
#[no_mangle]
pub unsafe extern "C" fn lh_rs_mdns_recovery(local: bool) {
    let task = &mut *core::ptr::addr_of_mut!(TASK);
    if task.is_none() {
        let now = lh_rs_time();
        if now < RETRY_AT {
            return;
        }
        RETRY_AT = now + 1_000_000;
        let Ok(recovery) = Box::try_new(run(local)) else {
            return;
        };
        *task = Some(Box::into_pin(recovery));
    }
    if let Some(task) = task.as_mut() {
        let result = task.as_mut().poll(&mut Context::from_waker(Waker::noop()));
        debug_assert!(matches!(result, Poll::Pending));
    }
}

fn network(local: bool) -> NetInfo {
    let mut net = NetInfo::default();
    unsafe { lh_rs_recovery_net(&mut net, local) };
    net
}

fn hostname() -> [u8; 33] {
    let mut name = [0; 33];
    unsafe { lh_rs_hostname(name.as_mut_ptr(), name.len()) };
    name
}

pub(crate) async fn run(local: bool) {
    loop {
        let net = network(local);
        let name = hostname();
        if net.connected && net.interface != 0 && net.ip4 != [0; 4] && name[0] != 0 {
            let changed = async {
                loop {
                    Timer::after_secs(1).await;
                    if network(local) != net || hostname() != name {
                        break;
                    }
                }
            };
            if matches!(select(changed, serve(&net, text(&name))).await, Either::First(())) {
                continue;
            }
        }
        Timer::after_secs(1).await;
    }
}

async fn serve(net: &NetInfo, name: &str) -> Result<(), Error> {
    let ipv6 = net.ip6.map(Ipv6Addr::from);
    let ip = Ipv4Addr::from(net.ip4);
    let addr4 = SocketAddr::V4(SocketAddrV4::new(MDNS_IPV4_BROADCAST_ADDR, MDNS_PORT));
    let addr6 = SocketAddr::V6(SocketAddrV6::new(MDNS_IPV6_BROADCAST_ADDR, MDNS_PORT, 0, net.interface));
    let mut socket = Net
        .bind(SocketAddr::V6(SocketAddrV6::new(Ipv6Addr::UNSPECIFIED, MDNS_PORT, 0, 0)),
            ip, net.interface)
        .await?;
    let (mut send, mut receive, mut multicast) = socket.split();
    multicast.join(IpAddr::V4(MDNS_IPV4_BROADCAST_ADDR)).await?;
    let ipv6_enabled = net.ipv6_count != 0
        && multicast.join(IpAddr::V6(MDNS_IPV6_BROADCAST_ADDR)).await.is_ok();
    let host = Host {
        hostname: name,
        ip,
        ipv6: if ipv6_enabled { &ipv6[..(net.ipv6_count as usize).min(ipv6.len())] } else { &[] },
    };
    let service = MdnsLocalService {
        name,
        service: "_http",
        protocol: "_tcp",
        service_protocol: "_http._tcp",
        port: 80,
        service_subtypes: empty(),
        txt_kvs: empty(),
    };
    let mut query = [0; 1232];
    let mut response = [0; 1232];
    let mut announcement = Instant::now();
    let mut announcements_left = 2;
    loop {
        // A busy or malformed multicast stream must yield to the HTTP loop.
        Timer::after_millis(1).await;
        let packet = receive.recv_from(&mut query);
        let (count, source) = if announcements_left > 0 {
            match select(packet, Timer::at(announcement)).await {
                Either::First(result) => result?,
                Either::Second(()) => {
                    let len = host.broadcast(&service, &mut response, 120, 120)?;
                    let _ = send.send_to(&response[..len], Address::Udp(addr4)).await;
                    if ipv6_enabled {
                        let _ = send.send_to(&response[..len], Address::Udp(addr6)).await;
                    }
                    announcements_left -= 1;
                    announcement = Instant::now() + rs_matter::utils::timers::Duration::from_secs(1);
                    continue;
                }
            }
        } else {
            packet.await?
        };
        let Address::Udp(source) = source else { continue };
        let Ok((len, mode)) =
            host.respond(&service, &query[..count], &mut response, 120, source.port() != MDNS_PORT)
        else {
            continue;
        };
        if len == 0 {
            continue;
        }
        let target = match mode {
            RespondMode::Skip => continue,
            RespondMode::Unicast => source,
            RespondMode::Multicast { delay } => {
                if delay {
                    let mut random = 0;
                    unsafe { lh_rs_random(&mut random, 1) };
                    Timer::after_millis(20 + u64::from(random % 101)).await;
                }
                if source.ip().to_canonical().is_ipv4() {
                    addr4
                } else if ipv6_enabled {
                    addr6
                } else {
                    continue;
                }
            }
        };
        let _ = send.send_to(&response[..len], Address::Udp(target)).await;
    }
}
