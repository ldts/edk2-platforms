# Qualcomm IQ-10 EVK (SA8797P) UEFI platform

This builds an EDK2/TianoCore UEFI firmware for the Qualcomm SA8797P
(Oryon) IQ-10 EVK, intended to run as the TF-A non-trusted firmware
(BL33). It reuses the shared Qualcomm silicon support:
`Silicon/Qualcomm/Library/GeniSerialPortLib` for the GENI UART console
and `Silicon/Qualcomm/KodiakPkg` KodiakLib for the Oryon memory map.

## Build

```
export WORKSPACE=<workspace>
export PACKAGES_PATH=$WORKSPACE/edk2:$WORKSPACE/edk2-platforms
export GCC_AARCH64_PREFIX=aarch64-linux-gnu-
. edk2/edksetup.sh BaseTools
build -a AARCH64 -t GCC -p Platform/Qualcomm/Iq10Evk/Iq10Evk.dsc
```

The firmware device `Build/Iq10Evk/<TARGET>_GCC/FV/IQ10EVK_EFI.fd` is
rebased to the BL33 load address and loaded by TF-A as BL33.
