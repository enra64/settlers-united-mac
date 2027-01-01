#!/usr/bin/perl
# Settlers IV HD patch under Wine: makes units and buildings visible.
# Changes 8 bytes in Plugins/S4HD-Patch.asi and keeps S4HD-Patch.asi.orig.
# Usage: hd-patch-fix.pl <folder of S4_Main.exe>
# Prints "already fixed" or "fixed". Exit code 2: unknown file, nothing was changed.
#
# S4HD-Manager.dll reads the result of LoadDDS() as 64 bits, but the function returns 32. Under
# Wine the upper half (EDX) is not 0, so success looks like an error. The fix adds "cdq" before
# the return, using a free padding byte.
#
# From s4hd-patch-fix.py of https://github.com/Yakubbu/settlers-united-linux, rewritten in Perl,
# which every Mac has. SPDX-License-Identifier: LGPL-2.1-or-later
use strict; use warnings;
my $file = ($ARGV[0] // '') . "/Plugins/S4HD-Patch.asi";
sub fail { print STDERR "error: $_[0]\n"; exit 2 }
open my $in, '<:raw', $file or fail("cannot read $file");
my $data = do { local $/; <$in> }; close $in;
my $head = qr/\xff\x75\x10\xff\x75\x0c\xe8/;
my $old = () = $data =~ /$head.{4}\x83\xc4\x2c\x5d\xc2\x14\x00\xcc/gs;
my $new = () = $data =~ /$head.{4}\x83\xc4\x2c\x99\x5d\xc2\x14\x00/gs;
if ($new == 1 && !$old) { print "already fixed\n"; exit 0 }
fail("this version of the HD patch is unknown, nothing was changed") unless $old == 1 && !$new;
sub save { my ($path, $bytes) = @_;
  open my $out, '>:raw', "$path.new" or fail("cannot write $path");
  print $out $bytes and close $out or fail("cannot write $path");
  rename "$path.new", $path or fail("cannot replace $path") }
save("$file.orig", $data);
$data =~ s/($head.{4}\x83\xc4\x2c)\x5d\xc2\x14\x00\xcc/$1\x99\x5d\xc2\x14\x00/s;
save($file, $data);
print "fixed\n";
