package SlurmBatch;

# ----------------------------------------------------------------------
# SlurmBatch — shared slurm/run submit + wait for prompt0 tasks.
#
# Same tools as processRuns (slurm/run, slurm-*.csh, squeue, hadd).
# Per-task differences are the spec: stage, wrapper, env, NJOBS, merge.
#
#   my $rc = SlurmBatch::run($ctx, {
#     name    => "minalyzer",
#     stage   => "mlzr",
#     abbr    => "m",            # sbatch -J: abbrRUN, plus -CHUNK when split
#     wrapper => $ctx->{slurm_analyzer_csh},
#     njobs   => 1,              # force one job (sort); else int(total/chunk)+1
#     chunk   => 100000,
#     total   => $nevents,
#     skip_if => $merged_file,   # ignored when ctx.force is set (./prompt -f)
#     env     => [ [STORAGE1 => $s], [DATADIR => $d], ... ],
#     job_env => sub { my ($j) = @_; return [ [ ANLZR => "-s$j->{skip} -e$j->{chunk}" ] ]; },
#     merge   => sub { ... },
#   });
# ----------------------------------------------------------------------

use strict;
use warnings;
use Exporter qw(import);
use Cwd qw(getcwd abs_path);
use File::Basename qw(dirname basename);
use File::Copy qw(move);
use File::Path qw(make_path);

use TaskLib qw(task_log);

our @EXPORT_OK = qw(run njobs prepare_dirs encode_replace hadd hadd_batch);

# ----------------------------------------------------------------------
sub njobs {
    my (%a) = @_;
    return 0 + $a{njobs} if defined $a{njobs} && $a{njobs} > 0;
    my $total = 0 + ($a{total} // 0);
    my $chunk = 0 + ($a{chunk} // 0);
    return 1 if $chunk < 1;
    return int($total / $chunk) + 1;
}

# ----------------------------------------------------------------------
# Move existing rundir/storage aside (processRuns: mv $dir $stage/old).
sub prepare_dirs {
    my ($ctx, $stage, $run) = @_;
    my $root = $ctx->{root} // "";
    die "SlurmBatch: root empty in ctx\n" if $root eq "";

    my $jobs_parent = "$root/slurm/jobs/$stage";
    my $stor_parent = "$root/slurm/storage1/$stage";
    my $rundir  = "$jobs_parent/$run";
    my $storage = "$stor_parent/$run";

    _rotate($rundir,  "$jobs_parent/old");
    _rotate($storage, "$stor_parent/old");
    make_path($rundir)  unless $ctx->{dry_run};
    make_path($storage) unless $ctx->{dry_run};
    return { rundir => $rundir, storage => $storage, storage_parent => $stor_parent };
}

sub _rotate {
    my ($dir, $old_parent) = @_;
    return unless -d $dir;
    make_path($old_parent);
    my $name = basename($dir);
    my $dest = "$old_parent/$name";
    if (-e $dest) {
        system("rm", "-rf", $dest);
        die "SlurmBatch: cannot remove $dest\n" if -e $dest;
    }
    # Move onto old/RUN. move(dir, old) tries to replace the old directory
    # itself, and that fails once old/ already exists.
    move($dir, $dest) or die "SlurmBatch: cannot mv $dir -> $dest: $!\n";
}

# ----------------------------------------------------------------------
# Normalize job_env / env extras to a list of [key, value] arrayrefs.
# Accepts [ [K => v], ... ] or a flat [ K => v, ... ].
sub _pairs {
    my ($extra) = @_;
    return () unless defined $extra && ref($extra) eq "ARRAY" && @$extra;
    if (ref($extra->[0]) eq "ARRAY") {
        return @$extra;
    }
    my @out;
    for (my $i = 0; $i + 1 < @$extra; $i += 2) {
        push @out, [ $extra->[$i], $extra->[$i + 1] ];
    }
    return @out;
}

# ----------------------------------------------------------------------
sub encode_replace {
    my ($pairs) = @_;
    my @parts;
    for my $p (@$pairs) {
        my ($k, $v) = @$p;
        next unless defined $k && $k ne "";
        $v = "" unless defined $v;
        if ($v =~ /\s/ || $v =~ /^-/) {
            $v =~ s/"/\\"/g;
            push @parts, "$k \"$v\"";
        } else {
            push @parts, "$k $v";
        }
    }
    return join("%", @parts);
}

# ----------------------------------------------------------------------
# Relative wrappers live next to this module (prod/prompt0/slurm/...).
# Absolute paths are left unchanged. Falls back to mu3eanca if the
# prompt0 file is not there (old run2025/scripts/... values).
sub _abs_wrapper {
    my ($ctx, $rel) = @_;
    $rel = "" unless defined $rel;
    return $rel if $rel =~ m{^/};
    my $prompt0 = abs_path(dirname(__FILE__));
    my $here = "$prompt0/$rel";
    return $here if -f $here;
    my $anca = $ctx->{mu3eanca} // "";
    my $legacy = ($anca ne "") ? "$anca/$rel" : "";
    return $legacy if $legacy ne "" && -f $legacy;
    return $here;
}

sub _queue_args {
    my ($q) = @_;
    $q = "" unless defined $q;
    $q =~ s/^["']|["']$//g;
    return grep { $_ ne "" } split /\s+/, $q;
}

sub _tar {
    my ($ctx) = @_;
    return $ctx->{tar_file} if defined $ctx->{tar_file} && $ctx->{tar_file} ne "";
    my $root = $ctx->{root} // "";
    my $wd   = $ctx->{workdir} // "";
    return ($root ne "" && $wd ne "") ? "$root/slurm/$wd.tar.gz" : "";
}

# ----------------------------------------------------------------------
sub _submit_one {
    my ($ctx, $name, $rundir, $cmd) = @_;
    task_log($ctx, $name, "SLURM: @$cmd");
    if ($ctx->{dry_run}) {
        task_log($ctx, $name, "DBX: @$cmd");
        return (0, "");
    }

    my $cwd = getcwd();
    chdir($rundir) or die "SlurmBatch: cannot chdir $rundir: $!\n";
    my $pid = open(my $rh, "-|", @$cmd);
    if (!defined $pid) {
        chdir($cwd);
        die "SlurmBatch: cannot run @$cmd: $!\n";
    }
    my $out = "";
    while (my $line = <$rh>) {
        $out .= $line;
        print $line;
    }
    close $rh;
    my $rc = $?;
    chdir($cwd) or die "SlurmBatch: cannot chdir back to $cwd: $!\n";
    if ($rc != 0) {
        task_log($ctx, $name, "slurm/run exited " . ($rc >> 8));
        return (0, "", $rc);
    }

    my $slurmid = 0;
    my $slurmout = "";
    for my $ln (split /\n/, $out) {
        if ($ln =~ /Submitted ->([0-9]*)<- with name/) {
            $slurmid = $1;
        }
        if ($ln =~ /batch submission: (\S+)/) {
            $slurmout = $1;
        }
    }
    if ($slurmid > 0) {
        task_log($ctx, $name, "SLURM job $slurmid -> $slurmout");
    }
    return ($slurmid, $slurmout, 0);
}

# ----------------------------------------------------------------------
sub wait_jobs {
    my ($ctx, $name, $rundir, $ids) = @_;
    my %m = %$ids;
    my $njobs = keys %m;
    return 1 if $njobs < 1;
    return 1 if $ctx->{dry_run};

    my $slurmids = "(" . join(", ", sort keys %m) . ")";
    task_log($ctx, $name, "slurmids = $slurmids, sleep 30 second before looking at logfiles");
    sleep(30);

    while ($njobs > 0) {
        if ($njobs > 20) {
            sleep(60);
        } elsif ($njobs > 10) {
            sleep(30);
        } else {
            sleep(10);
        }
        for my $sjob (keys %m) {
            my $result = `squeue -j $sjob 2>&1`;
            if ($result =~ /Invalid job id specified/) {
                task_log($ctx, $name, "SLURM job $sjob not found, probably hit time limit");
                delete $m{$sjob};
                $njobs = keys %m;
                next;
            }
            my $rel  = $m{$sjob};
            my $logf = "$rundir/$rel";
            my $tail = "no file yet\n";
            if (-e $logf) {
                $tail = `tail -1 "$logf"`;
            }
            print("    [$sjob:$rel] $tail");
            if ($tail =~ /This is the end, my friend/) {
                delete $m{$sjob};
            }
            $njobs = keys %m;
        }
    }
    task_log($ctx, $name, "all slurm jobs finished");
    return 1;
}

# ----------------------------------------------------------------------
# Returns 0 on success / skip-existing, 2 on failure.
sub run {
    my ($ctx, $spec) = @_;
    my $name  = $spec->{name}  // "slurm";
    my $stage = $spec->{stage} // die "SlurmBatch: spec.stage required\n";
    my $run   = $ctx->{run}    // die "SlurmBatch: ctx.run required\n";
    my $slurm = $ctx->{slurm_run} // "";
    die "SlurmBatch: slurm_run empty in ctx\n" if $slurm eq "";

    if (defined $spec->{skip_if} && $spec->{skip_if} ne "" && -e $spec->{skip_if}) {
        if ($ctx->{force}) {
            task_log($ctx, $name, "merged file $spec->{skip_if} already exists, redoing");
        } else {
            task_log($ctx, $name, "merged file $spec->{skip_if} already exists, skipping");
            return 0;
        }
    }

    my $tar = _tar($ctx);
    my $wrap = _abs_wrapper($ctx, $spec->{wrapper});
    if (!$ctx->{dry_run}) {
        die "SlurmBatch: tar missing: $tar (run ./prompt init)\n" unless -f $tar;
        die "SlurmBatch: wrapper missing: $wrap\n" unless -f $wrap;
        die "SlurmBatch: slurm/run missing: $slurm\n" unless -f $slurm || -x $slurm;
    }

    my $dirs = prepare_dirs($ctx, $stage, $run);
    task_log($ctx, $name, "rundir = $dirs->{rundir}, storage = $dirs->{storage}");

    my $njobs = njobs(
        njobs => $spec->{njobs},
        total => $spec->{total},
        chunk => $spec->{chunk},
    );
    my $chunk = 0 + ($spec->{chunk} // 0);
    my $total = 0 + ($spec->{total} // 0);
    task_log($ctx, $name, "NJOBS: $njobs  total=$total chunk=$chunk");

    my $interactive = $ctx->{interactive} ? 1 : 0;
    my @q = _queue_args($ctx->{slurm_queue} // "-p hourly");
    my @cmd0 = ((-x $slurm) ? ($slurm) : ($^X, $slurm), @q, "-t", $tar, "-c", $wrap);
    my $mem = $ctx->{slurm_mem} // "";
    push @cmd0, "-M", $mem if $mem ne "";
    if ($interactive) {
        push @cmd0, "-m", "interactive";
        task_log($ctx, $name, "interactive: run here and wait");
    }
    my $abbr = $spec->{abbr} // $stage;
    my $split = ($chunk > 0 || $njobs > 1) ? 1 : 0;

    my %ids;
    my @jobs;
    for (my $i = 0; $i < $njobs; $i++) {
        my $job = "${run}_$i";
        my $jname = $split ? "$abbr$run-$i" : "$abbr$run";
        my $skip = ($chunk > 0) ? $i * $chunk : 0;
        my @pairs = @{ $spec->{env} // [] };
        if ($spec->{job_env}) {
            my $extra = $spec->{job_env}->({
                i     => $i,
                njobs => $njobs,
                chunk => $chunk,
                total => $total,
                skip  => $skip,
                job   => $job,
                last  => ($i == $njobs - 1) ? 1 : 0,
            });
            push @pairs, _pairs($extra);
        }
        my $r = encode_replace(\@pairs);
        my @cmd = (@cmd0, "-j", $jname, "-r", $r, $job);
        my ($sid, $sout, $subrc) = _submit_one($ctx, $name, $dirs->{rundir}, \@cmd);
        if ($interactive && !$ctx->{dry_run} && $subrc) {
            task_log($ctx, $name, "interactive job $job failed");
            return 2;
        }
        push @jobs, $job;
        if ($sid > 0) {
            my $logrel = "tmp-$job/" . ($sout ne "" ? $sout : $job) . ".slurm.log";
            $ids{$sid} = $logrel;
        }
    }

    if ($ctx->{dry_run}) {
        if ($spec->{merge}) {
            $spec->{merge}->($ctx, {
                name    => $name,
                run     => $run,
                srun    => sprintf("%05d", $run),
                jobs    => \@jobs,
                rundir  => $dirs->{rundir},
                storage => $dirs->{storage},
                storage_parent => $dirs->{storage_parent},
            });
        }
        return 0;
    }
    if (!$interactive) {
        if (!keys %ids) {
            task_log($ctx, $name, "ERROR no slurm job submitted, something went wrong?!");
            return 2;
        }
        wait_jobs($ctx, $name, $dirs->{rundir}, \%ids);
    }

    if ($spec->{merge}) {
        $spec->{merge}->($ctx, {
            name    => $name,
            run     => $run,
            srun    => sprintf("%05d", $run),
            jobs    => \@jobs,
            rundir  => $dirs->{rundir},
            storage => $dirs->{storage},
            storage_parent => $dirs->{storage_parent},
        });
    }
    return 0;
}

# ----------------------------------------------------------------------
sub hadd {
    my ($ctx, $name, $out, @in) = @_;
    die "SlurmBatch: hadd output empty\n" if !defined $out || $out eq "";
    die "SlurmBatch: hadd has no inputs\n" unless @in;
    make_path(dirname($out));
    unlink($out) if -e $out;
    my @cmd = ("hadd", $out, @in);
    task_log($ctx, $name, "@cmd");
    if ($ctx->{dry_run}) {
        return 1;
    }
    my $rc = system(@cmd);
    if ($rc != 0) {
        task_log($ctx, $name, "hadd failed (" . ($rc >> 8) . "): $out");
        return 0;
    }
    task_log($ctx, $name, "merged root file: $out");
    return 1;
}

# ----------------------------------------------------------------------
# Same merge as hadd, submitted with sbatch and waited on. The login
# shell's environment (PATH to hadd) is exported by sbatch.
sub hadd_batch {
    my ($ctx, $name, $out, $rundir, @in) = @_;
    die "SlurmBatch: hadd output empty\n" if !defined $out || $out eq "";
    die "SlurmBatch: hadd has no inputs\n" unless @in;
    die "SlurmBatch: hadd rundir empty\n" if !defined $rundir || $rundir eq "";

    my $run = $ctx->{run} // "hadd";
    my $script = "$rundir/hadd.csh";
    my $log = "$rundir/hadd.slurm.log";
    my $err = "$rundir/hadd.slurm.err";
    my @q = _sbatch_queue($ctx);
    my @cmd = (
        "/usr/bin/sbatch", "-J", "m$run-hadd", @q, "--mem=8G",
        "-o", $log, "-e", $err, $script,
    );
    task_log($ctx, $name, "batch hadd: @cmd");
    if ($ctx->{dry_run}) {
        task_log($ctx, $name, "DBX: hadd $out @in");
        return 1;
    }

    make_path(dirname($out));
    make_path($rundir);
    unlink($out) if -e $out;
    _write_hadd_csh($script, $out, @in);

    my $pid = open(my $rh, "-|", @cmd);
    die "SlurmBatch: cannot run @cmd: $!\n" if !defined $pid;
    my $sout = "";
    while (my $line = <$rh>) {
        $sout .= $line;
        print $line;
    }
    close $rh;
    if ($? != 0) {
        task_log($ctx, $name, "sbatch hadd exited " . ($? >> 8));
        return 0;
    }
    my ($sid) = ($sout =~ /Submitted batch job\s+([0-9]+)/);
    if (!defined $sid || $sid <= 0) {
        task_log($ctx, $name, "sbatch hadd returned no job id");
        return 0;
    }
    task_log($ctx, $name, "SLURM hadd job $sid");
    wait_jobs($ctx, $name, $rundir, { $sid => "hadd.slurm.log" });

    # The log and the merged file can show up a moment after squeue drops the job.
    my $rc = _hadd_rc($log);
    if ($rc != 0 || !-s $out) {
        sleep 10;
        $rc = _hadd_rc($log);
    }
    if ($rc != 0 || !-s $out) {
        task_log($ctx, $name, "batch hadd failed (hadd_rc=$rc): $out");
        return 0;
    }
    task_log($ctx, $name, "merged root file: $out");
    return 1;
}

# Partition mu3e also needs the mu3e account (same as slurm/run).
sub _sbatch_queue {
    my ($ctx) = @_;
    my @q = _queue_args($ctx->{slurm_queue} // "-p hourly");
    my $part = "";
    my $has_A = 0;
    for (my $i = 0; $i < @q; $i++) {
        $has_A = 1 if $q[$i] eq "-A";
        $part = $q[$i + 1] if $q[$i] eq "-p" && $i + 1 < @q;
    }
    push @q, "-A", "mu3e" if $part eq "mu3e" && !$has_A;
    return @q;
}

sub _hadd_rc {
    my ($log) = @_;
    my $rc = -1;
    if (open my $lf, "<", $log) {
        while (my $line = <$lf>) {
            $rc = 0 + $1 if $line =~ /hadd_rc=(\d+)/;
        }
        close $lf;
    }
    return $rc;
}

sub _csh_quote {
    my ($s) = @_;
    $s =~ s/([\\\$\"`])/\\$1/g;
    return "\"$s\"";
}

sub _write_hadd_csh {
    my ($script, $out, @in) = @_;
    open my $fh, ">", $script or die "SlurmBatch: cannot write $script: $!\n";
    print $fh "#! /bin/csh -f\n";
    print $fh "hadd ", join(" ", map { _csh_quote($_) } ($out, @in)), "\n";
    print $fh "set rc = \$status\n";
    print $fh "echo \"hadd_rc=\$rc\"\n";
    print $fh "echo \"run: This is the end, my friend\"\n";
    print $fh "exit \$rc\n";
    close $fh or die "SlurmBatch: cannot close $script: $!\n";
    chmod 0755, $script;
}

1;
