#!/bin/bash
# inside the virtual machine: load the sequencer, run the port against aseqdump
cd "$1"; modprobe snd-seq; ls -la /dev/snd; chmod a+rw /dev/snd/seq
./seq_test; echo $? > seq_rc.txt; sync
