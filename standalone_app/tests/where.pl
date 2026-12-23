# perl tests/where.pl <app.map> <crash.txt>: names the functions behind "PebbleShell... +offset" lines
open M,$ARGV[0];my @s;while(<M>){push @s,[hex $1,$2] if /^([0-9a-f]{8}) [0-9a-f]{8} +\d+ {17}(\S.*)$/}
@s=sort{$a->[0]<=>$b->[0]}@s;my $b=0;
open C,$ARGV[1];while(<C>){chomp;if(/PebbleShell\S* \+([0-9a-f]+)/){my $a=hex($1)+$b;my $n;for(@s){last if $_->[0]>$a;$n=$_}printf "%s   %s +%x\n",$_,$n->[1],$a-$n->[0]}else{print "$_\n"}}
