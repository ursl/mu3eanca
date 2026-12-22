package Pipeline;

# ----------------------------------------------------------------------
# Pipeline
# ========
#
# Per-run task list for prompt0. Tasks are executable scripts in tasks/.
#
#   pipeline: beam
#   pipeline_alias: beam=midasmeta,cdb_eventstuffv2,skipSmallRuns,minalyzer,rdb_getRunRecord,minalyzer_pdf,fillQualityPixels,cdb_pixelqualitylm,mu3esort,mu3ecor26,mu3etrirec
#
# A comma-separated entry may be another alias. The alias is expanded in
# place. A name that is both an alias and a task script is the alias.
#
# CLI:  ./prompt [-P beam | -P t1,t2,...] run RUN [RUN ...]
#
# A task that exits non-zero stops the remaining tasks for that run
# (next run still starts). Exit 1 is a soft skip (e.g. skipSmallRuns);
# exit >= 2 is a hard failure (prompt exits non-zero at the end).
# A run that came from an A..B range and has no raw file is skipped
# before any task runs; that skip is not a hard failure.
# ----------------------------------------------------------------------

use strict;
use warnings;
use Exporter qw(import);
use File::Basename qw(dirname);
use File::Path qw(make_path);
use Cwd qw(abs_path);
use POSIX qw(strftime);
use IO::Handle;

use Prompt qw(prompt_context prompt_repo_dir);
use TaskLib qw(task_prefix year_for_run expand_year expand_ctx raw_file
    block_dir rdb_events mu3e_entries ctx_set);

our @EXPORT_OK = qw(
    pipeline_aliases
    pipeline_tasks
    pipeline_print
    pipeline_run
    pipeline_task_dir
    pool_long_from
);

# ----------------------------------------------------------------------
sub _strip {
    my ($s) = @_;
    return "" unless defined $s;
    $s =~ s/^\s+|\s+$//g;
    return $s;
}

# ----------------------------------------------------------------------
sub _stamp {
    return strftime("%y%m%d-%H%M%S", localtime);
}

# ----------------------------------------------------------------------
sub _log {
    print(task_prefix("pipeline"), @_, "\n");
}

# ----------------------------------------------------------------------
# Run a task script; stdout+stderr go to the parent's STDOUT (already teed).
# Returns the child exit code.
sub _run_task {
    my ($script, $run, $ctx) = @_;
    STDOUT->autoflush(1);

    my $pid = open(my $rh, "-|");
    die "pipeline: fork failed: $!\n" unless defined $pid;
    if ($pid == 0) {
        open STDERR, ">&STDOUT" or die "pipeline: dup STDERR: $!\n";
        exec($script, $run, $ctx) or die "pipeline: exec $script: $!\n";
    }
    my $buf;
    while (read($rh, $buf, 8192)) {
        print STDOUT $buf;
    }
    close $rh;
    return ($? == -1) ? 255 : ($? >> 8);
}

# ----------------------------------------------------------------------
sub pipeline_task_dir {
    my $here = abs_path(dirname(__FILE__));
    return "$here/tasks";
}

# ----------------------------------------------------------------------
# name => "t1,t2,..." from repeated pipeline_alias: name=t1,t2
# and optional pipeline_<name>: t1,t2 keys.
sub pipeline_aliases {
    my ($cfg) = @_;
    my %a;
    for my $k (sort keys %$cfg) {
        next unless $k =~ /^pipeline_(.+)$/;
        my $name = $1;
        next if $name eq "alias";
        next if ref($cfg->{$k});
        my $v = _strip($cfg->{$k});
        $a{$name} = $v if $v ne "";
    }
    my $raw = $cfg->{pipeline_alias};
    my @lines = ref($raw) eq "ARRAY" ? @$raw : (defined $raw ? ($raw) : ());
    for my $line (@lines) {
        $line = _strip($line);
        next if $line eq "";
        if ($line =~ /^([A-Za-z0-9_.-]+)\s*=\s*(.+)$/) {
            $a{$1} = _strip($2);
        } else {
            die "pipeline_alias must be name=task,task,... (got: $line)\n";
        }
    }
    return %a;
}

# ----------------------------------------------------------------------
# Expand alias names inside a comma list. Cycles die.
sub _expand_spec {
    my ($alias, $spec, $stack) = @_;
    $stack //= {};
    my @out;
    for my $tok (grep { $_ ne "" } map { _strip($_) } split(/,/, $spec)) {
        if (exists $alias->{$tok}) {
            die "pipeline: alias loop involving '$tok'\n" if $stack->{$tok};
            $stack->{$tok} = 1;
            push @out, _expand_spec($alias, $alias->{$tok}, $stack);
            delete $stack->{$tok};
        } else {
            push @out, $tok;
        }
    }
    return @out;
}

# ----------------------------------------------------------------------
sub pipeline_tasks {
    my ($cfg, $spec) = @_;
    $spec = _strip($spec // "");
    $spec = _strip($cfg->{pipeline} // "") if $spec eq "";
    die "pipeline: no pipeline (set pipeline: in the cfg or pass -P)\n"
        if $spec eq "";

    my %alias = pipeline_aliases($cfg);
    my @tasks = _expand_spec(\%alias, $spec);
    die "pipeline: empty task list\n" unless @tasks;
    return @tasks;
}

# ----------------------------------------------------------------------
# Filename token: alias (`beam`, `test`) or a comma-list turned into dashes.
sub pipeline_name {
    my ($cfg, $spec) = @_;
    $spec = _strip($spec // "");
    $spec = _strip($cfg->{pipeline} // "") if $spec eq "";
    $spec =~ s/,+/-/g;
    $spec =~ s/[^\w.-]+/_/g;
    return $spec ne "" ? $spec : "pipeline";
}

# ----------------------------------------------------------------------
# Comma list with spaces around commas treated as the same -P spec.
sub _spec_key {
    my ($s) = @_;
    $s = _strip($s);
    $s =~ s/\s*,\s*/,/g;
    return $s;
}

# ----------------------------------------------------------------------
# Task at which poolN/prodN drops this -P spec out of the slot count.
# pool_long_from lines are either a bare task (the default) or SPEC=TASK.
# An empty TASK means the child holds its slot until it exits.
# A spec with no line uses the bare default, or mu3esort when none is set.
sub pool_long_from {
    my ($cfg, $pipeline) = @_;
    my $raw = $cfg->{pool_long_from};
    my @lines = ref($raw) eq "ARRAY" ? @$raw : (defined $raw ? ($raw) : ());
    my $default = "mu3esort";
    my $spec = _spec_key($pipeline);
    my $matched;
    for my $line (@lines) {
        $line = _strip($line);
        next if $line eq "";
        if ($line =~ /^(.*?)=(.*)$/) {
            my $task = _strip($2);
            $task =~ s/^["']|["']$//g;
            $matched = $task if _spec_key($1) eq $spec;
        } else {
            my $task = $line;
            $task =~ s/^["']|["']$//g;
            $default = $task;
        }
    }
    return $matched if defined $matched;
    return $default;
}

# ----------------------------------------------------------------------
sub pipeline_known_tasks {
    my $dir = pipeline_task_dir();
    my @ids;
    if (opendir my $dh, $dir) {
        @ids = sort grep {
            $_ !~ /^\./ && $_ ne "TaskLib.pm" && -f "$dir/$_" && -x "$dir/$_"
        } readdir $dh;
        closedir $dh;
    }
    return @ids;
}

# ----------------------------------------------------------------------
sub pipeline_print {
    my ($cfg) = @_;
    my %alias = pipeline_aliases($cfg);
    my $def = _strip($cfg->{pipeline} // "");
    print(task_prefix("prompt"), "pipelines\n");
    print("  default:     ", ($def ne "" ? $def : "(unset)"), "\n");
    if (%alias) {
        for my $name (sort keys %alias) {
            print("  alias $name: $alias{$name}\n");
        }
    } else {
        print("  aliases:     (none)\n");
    }
    my @known = pipeline_known_tasks();
    print("  task scripts:", (@known ? " " . join(" ", @known) : " (none in tasks/)"), "\n");
}

# ----------------------------------------------------------------------
sub _quote {
    my ($v) = @_;
    return "" unless defined $v;
    return $v if $v =~ /^[A-Za-z0-9_.:\/@+=,-]*$/;
    $v =~ s/"/\\"/g;
    return "\"$v\"";
}

# ----------------------------------------------------------------------
sub _write_ctx {
    my ($path, $kv) = @_;
    open my $fh, ">", $path or die "pipeline: cannot write $path: $!\n";
    for my $k (sort keys %$kv) {
        next unless defined $kv->{$k};
        next if ref($kv->{$k});
        print $fh "$k: " . _quote($kv->{$k}) . "\n";
    }
    close $fh;
}

# ----------------------------------------------------------------------
sub _ctx_kv {
    my ($cfg, $pctx, $run) = @_;
    my $srun = sprintf("%05d", $run);
    my $year = year_for_run($cfg, $run);
    my $data = expand_year(_strip($cfg->{data_dir} // ""), $year);
    my $raw  = _strip($cfg->{raw_input_base} // "");
    $raw = "$data/raw" if $raw eq "" && $data ne "";
    $raw = expand_year($raw, $year);
    my $workdir = $pctx->{workdir} // "";
    my %kv = (
        run              => $run,
        srun             => $srun,
        year             => $year,
        platform         => $cfg->{_host} // "",
        prompt_config    => $cfg->{_prompt_config} // "",
        prompt_setup     => $cfg->{_prompt_setup} // "",
        batch_pipeline   => _strip($cfg->{batch_pipeline} // ""),
        dry_run          => $pctx->{dry_run} ? 1 : 0,
        no_upload        => $pctx->{no_upload} ? 1 : 0,
        force            => $pctx->{force} ? 1 : 0,
        interactive      => $pctx->{interactive} ? 1 : 0,
        root             => $pctx->{root} // "",
        parent           => $pctx->{parent} // "",
        workdir          => $workdir,
        data_dir         => $data,
        raw_dir          => $raw,
        raw_input_layout => $pctx->{raw_input_layout} // "runblock3",
        mlzr_dir         => ($data ne "" && $workdir ne "") ? "$data/mlzr/$workdir" : "",
        trirec_dir       => ($data ne "" && $workdir ne "") ? "$data/trirec/$workdir" : "",
        sort_dir         => ($data ne "" && $workdir ne "") ? "$data/sort/$workdir" : "",
        anacomba_dir     => ($data ne "" && $workdir ne "") ? "$data/anacomba/$workdir" : "",
        vertex_dir       => ($data ne "" && $workdir ne "") ? "$data/vertex/$workdir" : "",
        mu3eanca         => $pctx->{mu3eanca} // "",
        prompt_dir       => abs_path(dirname(__FILE__)),
        slurm_run        => $pctx->{slurm_run} // "",
        slurm_queue      => $pctx->{slurm_queue} // "",
        slurm_mem        => $pctx->{slurm_mem} // "",
        cdb_dbconn       => $pctx->{cdb_dbconn} // "",
        cdb_GT           => $pctx->{cdb_GT} // "",
        rdb_url          => $pctx->{rdb_url} // "",
        minalyzer_n_events => $pctx->{minalyzer_n_events} // 0,
        minalyzer_prescale => $pctx->{minalyzer_prescale} // 1,
        min_events       => $pctx->{min_events} // 0,
        cmake_libdir     => _strip($cfg->{cmake_libdir} // "lib"),
        slurm_analyzer_csh => _strip($cfg->{slurm_analyzer_csh} // ""),
        slurm_sort_csh     => _strip($cfg->{slurm_sort_csh} // ""),
        slurm_trirec_csh   => _strip($cfg->{slurm_trirec_csh} // ""),
        slurm_cor26_csh    => _strip($cfg->{slurm_cor26_csh} // ""),
        slurm_midasmeta_csh => _strip($cfg->{slurm_midasmeta_csh} // ""),
        slurm_anacomba_csh => _strip($cfg->{slurm_anacomba_csh} // ""),
        slurm_vertex_csh   => _strip($cfg->{slurm_vertex_csh} // ""),
        anacomba_n_events  => 0 + (_strip($cfg->{anacomba_n_events} // "0")),
        anacomba_hits      => 0 + (_strip($cfg->{anacomba_hits} // "4")),
        anacomba_detector  => 0 + (_strip($cfg->{anacomba_detector} // "39")),
        anacomba_run_class => _strip($cfg->{anacomba_run_class} // "Beam"),
        anacomba_yaml      => _strip($cfg->{anacomba_yaml} // "anaComba_2026.yaml"),
        sort_anlzr         => _strip($cfg->{sort_anlzr} //
            "--alignment.file=mu3e_alignment.root --conf trirec_threelayer_beam.conf"),
        trirec_anlzr       => _strip($cfg->{trirec_anlzr} //
            "--conf trirec_threelayer_beam.conf"),
        trirec_n_events    => 0 + (_strip($cfg->{trirec_n_events} // "2000000")),
        vertex_n_events    => 0 + (_strip($cfg->{vertex_n_events} // "2000000")),
        vertex_anlzr       => _strip($cfg->{vertex_anlzr} // ""),
        minalyzer_pdf_bin  => _strip($cfg->{minalyzer_pdf_bin} //
            "_build/Minalyzer_pdf"),
        minalyzer_pdf_rundir => _strip($cfg->{minalyzer_pdf_rundir} // "{mu3eana}"),
        minalyzer_pdf_csv  => _strip($cfg->{minalyzer_pdf_csv} // ""),
        minalyzer_pdf_mode => _strip($cfg->{minalyzer_pdf_mode} // "pdf"),
        minalyzer_pdf_ignore_fail => _strip($cfg->{minalyzer_pdf_ignore_fail} // ""),
        fill_quality_pixels_bin => _strip($cfg->{fill_quality_pixels_bin} //
            "bin/fillQualityPixels"),
        fill_quality_pixels_rundir => _strip($cfg->{fill_quality_pixels_rundir} //
            "{mu3eanca}/run2025/analysis"),
        fill_quality_pixels_meta => _strip($cfg->{fill_quality_pixels_meta} // ""),
        fill_detector_quality_payloads_bin => _strip(
            $cfg->{fill_detector_quality_payloads_bin} //
            "bin/mkQualityPayloadsWithDetectorStatusJSON"),
        fill_detector_quality_payloads_rundir => _strip(
            $cfg->{fill_detector_quality_payloads_rundir} //
            $cfg->{fill_quality_pixels_rundir} //
            "{mu3eanca}/run2026"),
        fill_detector_quality_payloads_status => _strip(
            $cfg->{fill_detector_quality_payloads_status} // ""),
        anasortframes_nbins => 0 + (_strip($cfg->{anasortframes_nbins} // "400")),
        cdb_json           => _strip($cfg->{cdb_json} // ""),
        cdb_pixelqualitylm_tag => _strip($cfg->{cdb_pixelqualitylm_tag} // ""),
        cdb_pixelqualitylm_comment => _strip($cfg->{cdb_pixelqualitylm_comment} // ""),
        cdb_pixelqualitylmv2_tag => _strip($cfg->{cdb_pixelqualitylmv2_tag} // ""),
        cdb_pixelqualitylmv2_comment => _strip($cfg->{cdb_pixelqualitylmv2_comment} // ""),
        cdb_eventstuffv2_tag => _strip($cfg->{cdb_eventstuffv2_tag} // ""),
        cdb_eventstuffv2_comment => _strip($cfg->{cdb_eventstuffv2_comment} // ""),
        cdb_eventstuffv3_tag => _strip($cfg->{cdb_eventstuffv3_tag} // ""),
        cdb_eventstuffv3_comment => _strip($cfg->{cdb_eventstuffv3_comment} // ""),
        cdb_payload_dir      => _strip($cfg->{cdb_payload_dir} // ""),
    );
    $kv{tar_file} = ($pctx->{root} ne "" && $workdir ne "")
        ? "$pctx->{root}/slurm/$workdir.tar.gz" : "";
    $kv{raw_file} = raw_file(\%kv, $run) if $raw ne "";
    for my $r (@{ $cfg->{setup_repos} // [] }) {
        next unless defined $r->{id} && $r->{id} ne "";
        $kv{ $r->{id} } = prompt_repo_dir($cfg, $r->{id});
    }
    # {cdb_json}/payloads — placeholders resolve against the context just built.
    $kv{cdb_payload_dir} = expand_ctx(\%kv, $kv{cdb_payload_dir});
    return \%kv;
}

# ----------------------------------------------------------------------
# Returns number of hard failures (task exit >= 2).
sub pipeline_run {
    my ($cfg, %opts) = @_;
    my @runs = @{ $opts{runs} // [] };
    die "pipeline: no run numbers (./prompt -P beam run 12345)\n" unless @runs;

    my @tasks = pipeline_tasks($cfg, $opts{pipeline});
    my $pname = pipeline_name($cfg, $opts{pipeline});
    my $tdir  = pipeline_task_dir();
    my @known = pipeline_known_tasks();
    my %known = map { $_ => 1 } @known;
    for my $t (@tasks) {
        die "pipeline: unknown task '$t' (have: "
            . (@known ? join(", ", @known) : "none") . ")\n"
            unless $known{$t};
    }

    my $pctx = prompt_context($cfg, %opts);
    my $dry  = $pctx->{dry_run} ? 1 : 0;
    my $hard = 0;

    _log("pipeline: " . join(",", @tasks)
        . "  runs=" . join(",", @runs)
        . ($pctx->{interactive} ? " (interactive)" : "")
        . ($pctx->{force} ? " (force)" : "")
        . ($dry ? " (dry-run)" : "")
        . ($pctx->{no_upload} ? " (no-upload)" : ""));

    my $from_range = $opts{range_runs} // {};

    for my $run (@runs) {
        die "pipeline: bad run number '$run'\n" unless $run =~ /^\d+$/;
        my $kv   = _ctx_kv($cfg, $pctx, $run);
        if ($from_range->{$run}) {
            my $rawf = raw_file($kv, $run);
            if (!-f $rawf) {
                _log("run $run absent ($rawf); skip");
                next;
            }
        }
        my $rdir = "$pctx->{root}/runs/" . sprintf("%05d", $run);
        my $ctx  = "$rdir/ctx.cfg";
        my $stamp = _stamp();
        my $logfile = "$rdir/$stamp-$pname.log";
        $kv->{log_stamp} = $stamp;
        $kv->{log_dir}   = $rdir;
        $kv->{log_file}  = $logfile;
        $kv->{pipeline_name} = $pname;
        if (!$dry) {
            make_path($rdir);
            _write_ctx($ctx, $kv);
        }

        my $tied = 0;
        if ($dry) {
            _log("would log to $logfile");
        } else {
            open my $tty, ">&", \*STDOUT or die "pipeline: dup STDOUT: $!\n";
            $tty->autoflush(1);
            open my $runlog, ">", $logfile or die "pipeline: cannot write $logfile: $!\n";
            $runlog->autoflush(1);
            print $runlog $opts{banner}, "\n" if defined $opts{banner} && $opts{banner} ne "";
            print $runlog task_prefix("pipeline"), "log $logfile\n";
            tie *STDOUT, "Pipeline::Tee", $tty, $runlog
                or die "pipeline: tie STDOUT: $!\n";
            $tied = 1;
        }

        my $err = "";
        eval {
            _record_counts($kv, $ctx, $dry);
            _log("run $run year=$kv->{year}  " . join(" -> ", @tasks));
            my $stopped = 0;
            for my $t (@tasks) {
                my $script = "$tdir/$t";
                if ($dry) {
                    _log("[$t] would: $script $run $ctx");
                    next;
                }
                _release_pool_slot($t);
                _log("[$t] start");
                my $exit = _run_task($script, $run, $ctx);
                if ($exit == 0) {
                    _log("[$t] ok");
                    next;
                }
                $stopped = 1;
                if ($exit == 1) {
                    _log("[$t] skip (exit 1); remaining tasks not run for run $run");
                } else {
                    _log("[$t] FAIL (exit $exit); remaining tasks not run for run $run");
                    $hard++;
                }
                last;
            }
            _log("run $run " . ($stopped ? "stopped" : "done"));
            1;
        } or do { $err = $@ || "pipeline: run $run failed\n"; };
        untie *STDOUT if $tied;
        die $err if $err;
    }
    return $hard;
}

# ----------------------------------------------------------------------
# n_events: MIDAS events from the RDB. n_frames: mu3e entries in the
# sort file, when that file is already there. Tasks that produce the
# sort file record n_frames themselves afterwards.
sub _record_counts {
    my ($kv, $ctxpath, $dry) = @_;
    my $run = $kv->{run};
    if (($kv->{rdb_url} // "") ne "") {
        my $n = rdb_events($kv, $run);
        _log("run $run n_events=$n");
        $kv->{n_events} = $n;
        ctx_set($ctxpath, n_events => $n) unless $dry;
    } else {
        _log("run $run n_events unset (rdb_url empty)");
    }

    my $sortdir = $kv->{sort_dir} // "";
    my $sorted = "";
    if ($sortdir ne "") {
        my $srun = sprintf("%05d", $run);
        $sorted = "$sortdir/" . block_dir($run) . "/run$srun-sorted.root";
    }
    if ($sorted ne "" && -f $sorted) {
        my $nf = mu3e_entries($kv, $sorted);
        _log("run $run n_frames=$nf");
        $kv->{n_frames} = $nf;
        ctx_set($ctxpath, n_frames => $nf) unless $dry;
    } else {
        _log("run $run n_frames unset"
            . ($sorted ne "" ? " (no sort file $sorted)" : ""));
    }
}

# ----------------------------------------------------------------------
# poolN/prodN: the child counts toward N until this task. Tell the parent
# once, then keep going in this same process. A direct ./prompt run has
# neither env var and does not write anything.
sub _release_pool_slot {
    my ($task) = @_;
    my $mark = $ENV{PROMPT_LONG_FROM} // "";
    return if $mark eq "" || $task ne $mark;
    return if $ENV{PROMPT_SLOT_RELEASED};
    my $fdn = $ENV{PROMPT_RELEASE_FD} // "";
    return if $fdn !~ /^\d+$/;
    $ENV{PROMPT_SLOT_RELEASED} = 1;
    my $fd = 0 + $fdn;
    open my $fh, ">&=$fd" or do {
        _log("[$task] slot release failed: $!");
        return;
    };
    $fh->autoflush(1);
    print $fh "$$\n";
    close $fh;
    _log("[$task] released the pool slot");
}

1;

# ----------------------------------------------------------------------
# Tee parent-process prints (and task output) to the terminal and one run log.
package Pipeline::Tee;
use strict;
use warnings;

sub TIEHANDLE {
    my ($class, $real, $log) = @_;
    bless { real => $real, log => $log }, $class;
}

sub PRINT {
    my $self = shift;
    my $ok1 = print { $self->{real} } @_;
    my $ok2 = print { $self->{log} } @_;
    return $ok1 && $ok2;
}

sub PRINTF {
    my $self = shift;
    my $fmt  = shift;
    return $self->PRINT(sprintf($fmt, @_));
}

1;
