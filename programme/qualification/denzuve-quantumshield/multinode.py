#!/usr/bin/env python3
"""QS-04: two fresh loopback daemons, isolated diagnostic build, disposable funds."""
import argparse
import base64
from decimal import Decimal
import json
import os
from pathlib import Path
import secrets
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "denzuve-core/test/functional"))
from test_framework.messages import tx_from_hex

class RPCError(RuntimeError):
    def __init__(self, error):
        self.code = error.get("code")
        super().__init__(str(error))

def require(condition, message):
    if not condition:
        raise AssertionError(message)

def eventually(fn, message, seconds=180):
    end = time.monotonic() + seconds
    last = None
    while time.monotonic() < end:
        try:
            last = fn()
            if last:
                return
        except (OSError, RPCError) as exc:
            last = str(exc)
        time.sleep(0.25)
    raise AssertionError(f"{message}: {last}")

def ports(count):
    sockets = []
    try:
        for _ in range(count):
            sock = socket.socket()
            sock.bind(("127.0.0.1", 0))
            sockets.append(sock)
        return [s.getsockname()[1] for s in sockets]
    finally:
        for sock in sockets:
            sock.close()

class Node:
    def __init__(self, daemon, root, rpcport, p2pport):
        self.daemon, self.root, self.rpcport, self.p2pport = daemon, root, rpcport, p2pport
        root.mkdir(mode=0o700)
        self.conf = root / "denzuve.conf"
        self.conf.write_text("")
        self.password = secrets.token_hex(32)
        self.proc = None
        self.output = None

    def rpc(self, method, *args, wallet=None, named=None):
        path = "/" if wallet is None else "/wallet/" + wallet
        data = json.dumps({"jsonrpc":"2.0","id":1,"method":method,
                           "params":args if named is None else named}).encode()
        auth = base64.b64encode(("qs:" + self.password).encode()).decode()
        request = urllib.request.Request(f"http://127.0.0.1:{self.rpcport}{path}",
            data=data, headers={"Authorization":"Basic "+auth,"Content-Type":"application/json"})
        try:
            with urllib.request.urlopen(request, timeout=900) as response:
                result=json.loads(response.read(), parse_float=Decimal)
        except urllib.error.HTTPError as error:
            result=json.loads(error.read(), parse_float=Decimal)
        if result.get("error"):
            raise RPCError(result["error"])
        return result["result"]

    def start(self):
        self.output = (self.root / "process.log").open("ab")
        self.proc = subprocess.Popen([str(self.daemon), "-chain=regtest",
            f"-datadir={self.root}", f"-conf={self.conf}", "-server=1",
            f"-rpcport={self.rpcport}", "-rpcbind=127.0.0.1", "-rpcallowip=127.0.0.1",
            "-rpcuser=qs", f"-rpcpassword={self.password}",
            f"-port={self.p2pport}", f"-bind=127.0.0.1:{self.p2pport}",
            "-listen=1","-listenonion=0","-connect=0","-dnsseed=0","-fixedseeds=0",
            "-acceptnonstdtxn=0","-addresstype=legacy","-changetype=legacy",
            "-keypool=3","-fallbackfee=0.001","-maxconnections=32","-debug=net","-privatebroadcast=0"],
            stdout=self.output, stderr=subprocess.STDOUT)
        def ready():
            if self.proc.poll() is not None:
                raise AssertionError(f"daemon exited {self.proc.returncode}")
            return self.rpc("getblockchaininfo")["chain"] == "regtest"
        eventually(ready,"daemon failed to become ready",120)

    def stop(self):
        if self.proc is None:
            return
        try:
            if self.proc.poll() is None:
                self.rpc("stop")
                self.proc.wait(timeout=120)
            require(self.proc.returncode == 0, f"unclean daemon exit {self.proc.returncode}")
        finally:
            if self.proc.poll() is None:
                self.proc.kill()
                self.proc.wait()
            self.output.close()
            self.proc = None

    def tip(self):
        return self.rpc("getbestblockhash")

    def mine(self,n,address):
        before=self.rpc("getblockcount")
        blocks=self.rpc("generatetoaddress",n,address)
        require(len(blocks)==n and self.rpc("getblockcount")==before+n,"native mining failed")
        require(self.tip()==blocks[-1],"mined block not active")
        return blocks[-1]

def reject(fn, message, contains=None):
    try:
        fn()
    except RPCError as error:
        if contains is not None:
            require(contains in str(error),f"{message}: unexpected RPC failure {error}")
        return
    raise AssertionError(message)

def connect(a,b):
    a.rpc("addnode",f"127.0.0.1:{b.p2pport}","onetry")
    # Eight automatic connection slots leave no inbound capacity: the native
    # connman reserves eight full-relay slots, two block-relay slots and a feeler.
    # Require completed protocol handshakes rather than transient TCP sockets.
    def handshakes_complete():
        peers_a, peers_b = a.rpc("getpeerinfo"), b.rpc("getpeerinfo")
        return all(any(p.get("version",0)>0 and p.get("subver") and
                       p.get("bytesrecv_per_msg",{}).get("pong",0)>0
                       for p in peers) for peers in (peers_a,peers_b))
    a.rpc("ping"); b.rpc("ping")
    eventually(handshakes_complete,"loopback P2P handshake failed")
    print("PASS: two loopback P2P protocol handshakes",flush=True)

def sync(a,b):
    eventually(lambda:a.tip()==b.tip(),"nodes did not converge")

def wallet_balance(node,name,value):
    eventually(lambda:node.rpc("getbalances",wallet=name)["mine"]["trusted"]==value,
               f"{name} wallet balance mismatch")

def run(a,b):
    a.start(); b.start()
    for node in (a,b):
        status=node.rpc("getquantumshieldinfo")
        require(status["chain"]=="regtest" and status["activation_height"]==21
                and status["activation_status"]=="scheduled"
                and not status["fixture_enforcement_enabled"],"wrong diagnostic network/schedule")
        require(status["candidate_native_paths_built"] and status["candidate_wallet_built"]
                and status["provider_available"],"missing native feature/provider")
        require(node.rpc("getblockcount")==0,"nonempty data directory")
    connect(a,b)
    a.rpc("createwallet","payer",False,False,"",False,True,True)
    passphrase="disposable-"+secrets.token_hex(24)
    b.rpc("createwallet","owner",False,False,passphrase,False,True,True)
    b.rpc("walletpassphrase",passphrase,1800,wallet="owner")
    backup=b.root/"protected-backup.dat"
    reject(lambda:b.rpc("getquantumshieldaddress",str(backup),wallet="owner"),
           "protected receiving enabled before activation","Protected receiving unavailable")
    mine_addr=a.rpc("getnewaddress","","legacy",wallet="payer")
    a.mine(21,mine_addr); sync(a,b)
    for node in (a,b):
        info=node.rpc("getquantumshieldinfo")
        require(info["activation_status"]=="active" and info["consensus_integrated"],
                "native consensus did not activate")
        require(not node.rpc("getblockchaininfo")["initialblockdownload"],"unexpected IBD")
    b.rpc("walletlock",wallet="owner")
    reject(lambda:b.rpc("getquantumshieldaddress",str(backup),wallet="owner"),
           "locked wallet issued a protected address","Protected receiving unavailable")
    b.rpc("walletpassphrase",passphrase,1800,wallet="owner")
    pair=b.rpc("getquantumshieldaddress",str(backup),wallet="owner")
    require(backup.is_file() and backup.stat().st_size>0,"protected backup missing")
    address,commitment=pair["address"],pair["commitment"]
    require(address.startswith("dzuvrt1") and len(commitment)==64,"bad protected address")
    require(a.rpc("validateaddress",address)["isvalid"],"peer rejected protected address")
    funding=a.rpc("sendtoaddress",wallet="payer",named={"address":address,"amount":1,"fee_rate":10})
    eventually(lambda:funding in b.rpc("getrawmempool"),"funding did not relay")
    fund_block=a.mine(1,mine_addr); sync(a,b)
    decoded=a.rpc("getblock",fund_block,2)
    ftx=next(tx for tx in decoded["tx"] if tx["txid"]==funding)
    protected=[v for v in ftx["vout"] if v["scriptPubKey"]["hex"]=="5220"+commitment]
    require(len(protected)==1 and protected[0]["value"]==Decimal(1),"wrong funding output")
    vout=protected[0]["n"]
    wallet_balance(b,"owner",Decimal(1))
    # Restore a backup made before funding on a different node; rescan via RPC.
    a.rpc("restorewallet","restored",str(backup),True)
    wallet_balance(a,"restored",Decimal(1))
    reject(lambda:a.rpc("walletpassphrase","wrong",1800,wallet="restored"),
           "wrong passphrase accepted")
    a.rpc("walletpassphrase",passphrase,1800,wallet="restored")
    payback=a.rpc("getnewaddress","","legacy",wallet="payer")
    unsigned=a.rpc("createrawtransaction",[{"txid":funding,"vout":vout}],{payback:0.999})
    approval=a.rpc("previewquantumshieldspend",unsigned,commitment,wallet="restored")
    require(approval["fee"]==Decimal("0.001") and approval["tip"]==fund_block,"bad spend approval")
    reject(lambda:a.rpc("submitquantumshieldspend",unsigned,commitment,approval["approval"],
                        approval["tip"],0.0009,wallet="restored"),
           "fee ceiling ignored","approval no longer matches")
    print("PASS: activation, encrypted receiving RPC, P2P funding, pre-funding backup restoration",flush=True)
    # Separate peers before submitting the valid spend. Peer B independently
    # checks a corrupted witness without ever receiving the genuine tx first.
    b.rpc("setnetworkactive",False)
    eventually(lambda:a.rpc("getconnectioncount")==0,"peer did not disconnect")
    txid=a.rpc("submitquantumshieldspend",unsigned,commitment,approval["approval"],
               approval["tip"],0.001,wallet="restored")
    require(txid in a.rpc("getrawmempool"),"protected spend not admitted")
    raw=a.rpc("getrawtransaction",txid)
    tx=tx_from_hex(raw)
    stack=tx.wit.vtxinwit[0].scriptWitness.stack
    require(len(stack)==4,"expected hybrid witness")
    sig=bytearray(stack[3]); sig[0]^=1; stack[3]=bytes(sig)
    bad=tx.serialize_with_witness().hex()
    require(not b.rpc("testmempoolaccept",[bad])[0]["allowed"],"peer accepted corrupt signature")
    require(b.rpc("testmempoolaccept",[raw])[0]["allowed"],"peer rejected valid signature")
    spent=a.mine(1,mine_addr)
    require(a.rpc("gettxout",funding,vout) is None,"funded output unspent after mining")
    # Competing longer chain on B contains no spend. A must reorganize and
    # re-admit the valid transaction from its disconnected block.
    b.mine(2,payback)
    fork=b.tip()
    require(fork!=spent,"competing chain was not created")
    b.rpc("setnetworkactive",True); connect(a,b); sync(a,b)
    require(a.tip()==fork,"longer fork did not win")
    eventually(lambda:txid in a.rpc("getrawmempool"),"valid spend not re-admitted after reorg")
    # Native reorg admission restores local mempool state, not an immediate
    # broadcast guarantee. Wallet periodic rebroadcast is intentionally delayed.
    # Require the exact original witness to survive reorg, and exercise the
    # supported explicit rebroadcast path on A (never inject it into B).
    recovered=a.rpc("getrawtransaction",txid)
    require(recovered==raw,"reorg changed the original protected witness")
    require(a.rpc("sendrawtransaction",recovered)==txid,"explicit rebroadcast failed")
    eventually(lambda:txid in b.rpc("getrawmempool"),"reorg spend did not propagate after explicit rebroadcast")
    require(b.rpc("getrawtransaction",txid)==raw,"peer received a different protected witness")
    print("PASS: reorg mempool recovery and exact protected witness P2P rebroadcast",flush=True)
    final=a.mine(1,mine_addr); sync(a,b)
    require(a.tip()==final and b.tip()==final,"reconfirmed spend did not converge")
    for node,name in ((a,"restored"),(b,"owner")):
        require(node.rpc("gettxout",funding,vout) is None,"spent output returned")
        wallet_balance(node,name,Decimal(0))
    print("PASS: protected spend RPC, independent corrupt/valid witness checks, fork/reorg and reconfirmation",flush=True)
    # Both nodes are cleanly restarted from their actual on-disk state.
    a.stop(); b.stop(); a.start(); b.start(); connect(a,b); sync(a,b)
    for node,name in ((a,"restored"),(b,"owner")):
        require(node.tip()==final,"restart lost chain tip")
        require(name in node.rpc("listwallets"),"startup wallet not restored")
        require(node.rpc("getquantumshieldinfo")["consensus_integrated"],"activation lost on restart")
        require(node.rpc("gettxout",funding,vout) is None,"restart resurrected spent output")
        wallet_balance(node,name,Decimal(0))
    print("QS04_PASS: two independent native daemons; RPC, P2P, fork/reorg, backup recovery and clean restart",flush=True)

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--daemon",type=Path,required=True)
    p.add_argument("--work",type=Path,required=True)
    args=p.parse_args()
    require(args.daemon.is_file(),"daemon missing")
    # Never reuse a working data directory.
    args.work.mkdir(mode=0o700)
    rpc0,p2p0,rpc1,p2p1=ports(4)
    a=Node(args.daemon.resolve(),args.work.resolve()/"node0",rpc0,p2p0)
    b=Node(args.daemon.resolve(),args.work.resolve()/"node1",rpc1,p2p1)
    try:
        run(a,b)
    finally:
        for node in (a,b):
            try:
                node.stop()
            finally:
                log=node.root/"regtest/debug.log"
                if sys.exc_info()[0] is not None:
                    for path in (node.root/"process.log",log):
                        if path.exists():
                            print(str(path),flush=True)
                            print("\n".join(path.read_text(errors="replace").splitlines()[-40:]),flush=True)

if __name__=="__main__":
    main()
