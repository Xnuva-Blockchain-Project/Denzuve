Sample configuration files for:
```
systemd: bitcoind.service
Upstart: bitcoind.conf
OpenRC:  bitcoind.openrc
         bitcoind.openrcconf
CentOS:  bitcoind.init
macOS:   org.bitcoin.bitcoind.plist
```
have been made available to assist packagers in creating node packages here.

See [doc/init.md](../../doc/init.md) for more information.

Denzuve development examples: `denzuved-regtest.service.example` and `denzuve-regtest.conf.example`; headless examples are in `../denzuve/`. Never install over live services. The Bitcoin service files above are historical upstream packaging references.
