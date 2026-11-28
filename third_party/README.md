# Third-party code

The Bluetooth transport (SceBt patching, HCI/L2CAP hooks, bonding storage) is
adapted from [vita-ns-controller](https://github.com/kyokuheishin/vita-ns-controller)
by kyokuheishin, under the MIT licence in `vita-ns-controller-LICENSE`.

`vita-ns-controller-THIRD_PARTY_NOTICES.md` is that project's own notice file,
kept as shipped. The Switch Pro Controller protocol it describes
(`protocol/procon.c`) is not part of this project; it was replaced by the DS4
protocol in `protocol/ds4.c`.
