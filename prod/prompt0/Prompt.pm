package Prompt;

# ----------------------------------------------------------------------
# Prompt
# ======
#
# prompt0 production area: dated workdir under setup_basedir, with one
# git checkout per [repo] block (mu3e, minalyzer, extra packages).
#
# Config + host overlay: ProdConfig (host-<platform>.cfg).
# Git clone/build/relink: Setup (../common).
#
# History
#         2026/09/02 first shot (setup / init / status)
# ----------------------------------------------------------------------

use strict;
use warnings;
use Exporter qw(import);
use Cwd qw(getcwd abs_path);
use File::Path qw(make_path remove_tree);

our @EXPORT_OK = qw(
    prompt_platform
    prompt_apply_area
    prompt_context
    prompt_repo_dir
    prompt_setup
    prompt_init
    prompt_bootstrap
    prompt_status
    prompt_list
    prompt_cleanup
    prompt_link
);

# ----------------------------------------------------------------------
sub _strip {
    my ($s) = @_;
    return "" unless defined $s;
    $s =~ s/^\s+|\s+$//g;
    return $s;
}

# ----------------------------------------------------------------------
sub _prefix {
    my $now = localtime;
    return "$now/prompt         / ";
}

# ----------------------------------------------------------------------
sub _log {
    print(_prefix(), @_, "\n");
}

# ----------------------------------------------------------------------
sub _run {
    my ($ctx, @cmd) = @_;
    _log("cmd: @cmd");
    return if $ctx->{dry_run};
    system(@cmd);
    die "Command failed: @cmd\n" if $? != 0;
}

# ----------------------------------------------------------------------
sub _cfg_list {
    my ($cfg, $key, @default) = @_;
    my $raw = $cfg->{$key};
    return @default unless defined $raw;
    if (ref($raw) eq "ARRAY") {
        my @items = grep { $_ ne "" } map { _strip($_) } @$raw;
        return @items ? @items : @default;
    }
    my @items = grep { $_ ne "" } split(/[\s,]+/, _strip($raw));
    return @items ? @items : @default;
}

# ----------------------------------------------------------------------
# merlin-l-00x is merlin6; login00x / merlin7 is merlin7.
# Explicit -H / PROMPT_HOST wins.
sub prompt_platform {
    my ($cli_host) = @_;
    return $cli_host if defined $cli_host && $cli_host ne "";
    return $ENV{PROMPT_HOST} if defined $ENV{PROMPT_HOST} && $ENV{PROMPT_HOST} ne "";
    require Sys::Hostname;
    my $h = Sys::Hostname::hostname();
    $h =~ s/\..*//;
    return "merlin6" if $h =~ /^merlin-l-/i || $h =~ /^merlin6$/i;
    return "merlin7" if $h =~ /^login00/i   || $h =~ /^merlin7$/i;
    return $h;
}

# ----------------------------------------------------------------------
# Dated production area: {host setup_basedir}/{prompt_workdir}/...
sub prompt_apply_area {
    my ($cfg, %opts) = @_;
    return $cfg if $cfg->{_prompt_area_applied};

    my $parent = _strip($cfg->{setup_basedir} // $cfg->{mu3e_relval_basedir} // "");
    $cfg->{_host_setup_basedir} = $parent;

    my $wd = _strip($opts{setup_name} // $cfg->{prompt_workdir} // $cfg->{version} // "");
    if ($wd ne "") {
        $wd =~ s/[\/\s]/_/g;
        $cfg->{prompt_workdir} = $wd;
        if ($parent ne "") {
            $cfg->{setup_basedir} = "$parent/$wd";
        }
    }
    $cfg->{_prompt_area_applied} = 1;
    return $cfg;
}

# ----------------------------------------------------------------------
sub prompt_repo_dir {
    my ($cfg, $id) = @_;
    my $root = _strip($cfg->{setup_basedir} // "");
    for my $r (@{ $cfg->{setup_repos} // [] }) {
        next unless $r->{id} eq $id;
        return "$root/$r->{workdir}";
    }
    return "$root/$id";
}

# ----------------------------------------------------------------------
# workdir and id of every [repo] in this config.
sub _repo_names {
    my ($cfg) = @_;
    my %have;
    for my $r (@{ $cfg->{setup_repos} // [] }) {
        my $id = _strip($r->{id} // "");
        my $wd = _strip($r->{workdir} // "");
        $have{$id} = 1 if $id ne "";
        $have{$wd} = 1 if $wd ne "";
    }
    return %have;
}

# ----------------------------------------------------------------------
# tar_packages from the cfg, limited to repos this config actually checks out.
# A name left over from prompt-base.cfg (anacomba, after v11 dropped that
# [repo]) is omitted. A listed repo whose directory is missing still fails
# in _make_tar.
sub _tar_packages {
    my ($cfg) = @_;
    my %have = _repo_names($cfg);
    return grep { $have{$_} } _cfg_list($cfg, "tar_packages", qw(mu3e minalyzer anacomba));
}

# ----------------------------------------------------------------------
sub prompt_context {
    my ($cfg, %opts) = @_;
    prompt_apply_area($cfg, %opts);
    require Setup;
    my $root    = _strip($cfg->{setup_basedir} // "");
    my $workdir = _strip($cfg->{prompt_workdir} // "");
    my $anca = _strip($cfg->{mu3eanca} // "");
    my $slurm_run = _strip($cfg->{slurm_run} // "");
    $slurm_run = "$anca/slurm/run" if $slurm_run eq "" && $anca ne "";

    require TaskLib;
    my $year = TaskLib::year_for_run($cfg);
    my $data    = TaskLib::expand_year(_strip($cfg->{data_dir} // ""), $year);
    my $raw     = _strip($cfg->{raw_input_base} // "");
    $raw = "$data/raw" if $raw eq "" && $data ne "";
    $raw = TaskLib::expand_year($raw, $year);

    return {
        cfg            => $cfg,
        root           => $root,
        parent         => _strip($cfg->{_host_setup_basedir} // ""),
        workdir        => $workdir,
        year           => $year,
        data_dir       => $data,
        raw_dir        => $raw,
        mlzr_dir       => ($data ne "" && $workdir ne "") ? "$data/mlzr/$workdir" : "",
        trirec_dir     => ($data ne "" && $workdir ne "") ? "$data/trirec/$workdir" : "",
        sort_dir       => ($data ne "" && $workdir ne "") ? "$data/sort/$workdir" : "",
        anacomba_dir   => ($data ne "" && $workdir ne "") ? "$data/anacomba/$workdir" : "",
        vertex_dir     => ($data ne "" && $workdir ne "") ? "$data/vertex/$workdir" : "",
        mu3eanca       => $anca,
        slurm_run      => $slurm_run,
        slurm_queue    => _strip($cfg->{slurm_queue} // "-p hourly"),
        slurm_mem      => _strip($opts{slurm_mem} // ""),
        raw_input_layout => _strip($cfg->{raw_input_layout} // "runblock3"),
        cdb_dbconn     => _strip($cfg->{cdb_dbconn} // ""),
        cdb_GT         => _strip($cfg->{cdb_GT} // ""),
        rdb_url        => _strip($cfg->{rdb_url} // ""),
        minalyzer_n_events => 0 + (_strip($cfg->{minalyzer_n_events} // "2000")),
        minalyzer_prescale => 0 + (_strip($cfg->{minalyzer_prescale} // "1")),
        min_events     => 0 + (_strip($cfg->{min_events} // "10000")),
        slurm_stages   => [ _cfg_list($cfg, "slurm_stages", qw(mlzr trirec sort cor26 mmeta anacomba vertex postdqm)) ],
        tar_packages   => [ _tar_packages($cfg) ],
        data_products  => [qw(mlzr trirec sort anacomba vertex)],
        dry_run        => $opts{dry_run} // 0,
        no_upload      => $opts{no_upload} ? 1 : 0,
        force          => $opts{force} ? 1 : 0,
        interactive    => $opts{interactive} ? 1 : 0,
        jobs           => $opts{jobs},
    };
}

# ----------------------------------------------------------------------
sub prompt_setup {
    my ($cfg, %opts) = @_;
    prompt_apply_area($cfg, %opts);
    my $ctx = prompt_context($cfg, %opts);
    die "prompt: setup_basedir required in host overlay (host-<platform>.cfg)\n"
        if $ctx->{parent} eq "";
    die "prompt: prompt_workdir required in version config\n"
        if $ctx->{workdir} eq "";
    _log("setup production area $ctx->{root}");
    require Setup;
    Setup::setup_run_config($cfg, %opts);
}

# ----------------------------------------------------------------------
sub _write_githashes {
    my ($ctx, $cfg) = @_;
    my $path = "$ctx->{root}/githashes";
    _log("githashes: $path");
    return if $ctx->{dry_run};

    open my $fh, ">", $path or die "prompt: cannot write $path: $!\n";
    my @dirs;
    for my $r (@{ $cfg->{setup_repos} // [] }) {
        push @dirs, [ $r->{id}, "$ctx->{root}/$r->{workdir}" ];
    }
    for my $extra (_cfg_list($cfg, "githash_extra")) {
        push @dirs, [ $extra, "$ctx->{root}/$extra" ];
    }
    for my $pair (@dirs) {
        my ($label, $dir) = @$pair;
        print $fh "===== $label ($dir) =====\n";
        if (-d "$dir/.git" || -f "$dir/.git") {
            my $log = `git -C "$dir" --no-pager log -n 1 2>/dev/null`;
            print $fh ($log ne "" ? $log : "(no git log)\n");
        } else {
            print $fh "(not a git checkout)\n";
        }
        print $fh "\n";
    }
    close $fh;
    _log("githashes written");
}

# ----------------------------------------------------------------------
sub _run_alignment {
    my ($ctx, $cfg) = @_;
    my $mu3e = prompt_repo_dir($cfg, "mu3e");
    my $exe  = "$mu3e/_build/mu3eSim/mu3eSim";
    my $run  = "$mu3e/run";
    my $conf = _strip($cfg->{sim_conf} // "sim_beam.json");
    my $out  = _strip($cfg->{alignment_output} // "mu3e_alignment.root");
    my $nrun = 0 + (_strip($cfg->{sim_run_id} // "1"));
    my $nev  = 0 + (_strip($cfg->{sim_n_events} // "1"));

    _log("alignment mu3eSim conf=$conf output=$run/$out");
    if (!$ctx->{dry_run}) {
        die "prompt: mu3e missing: $mu3e (run ./prompt setup first)\n" unless -d $mu3e;
        die "prompt: mu3eSim missing: $exe (run ./prompt setup first)\n"
            unless -x $exe || -f $exe;
        make_path($run);
        die "prompt: sim conf missing: $run/$conf\n" unless -f "$run/$conf";
    }
    my $cwd = getcwd();
    chdir($run) or die "Cannot chdir $run: $!\n" unless $ctx->{dry_run};
    _run($ctx, $exe, "--run", $nrun, "-n", $nev, "--conf", $conf, "--output", $out);
    chdir($cwd) unless $ctx->{dry_run};
}

# ----------------------------------------------------------------------
sub _make_tar {
    my ($ctx, $cfg) = @_;
    my $root = $ctx->{root};
    my $tar  = "slurm/$ctx->{workdir}.tar.gz";
    my @pkgs = @{ $ctx->{tar_packages} };
    die "prompt: tar_packages empty\n" unless @pkgs;

    _log("tar $root/$tar  packages=@pkgs");
    if (!$ctx->{dry_run}) {
        make_path("$root/slurm");
        for my $p (@pkgs) {
            die "prompt: tar package missing: $root/$p (run ./prompt setup first)\n"
                unless -d "$root/$p";
        }
    }
    my $cwd = getcwd();
    chdir($root) or die "Cannot chdir $root: $!\n" unless $ctx->{dry_run};
    unlink("$root/$tar") if !$ctx->{dry_run} && -e "$root/$tar";
    # CMakeFiles holds .o and precompiled headers (*.gch). The jobs run the
    # linked binaries under _build/, not those intermediates.
    _run(
        $ctx, "tar", "zcvf", $tar,
        "--exclude", ".git",
        "--exclude", "mu3e/install",
        "--exclude", "minalyzer/json_output",
        "--exclude", "minalyzer/root_output_files",
        "--exclude", "anacomba/anacomba-build",
        "--exclude", "CMakeFiles",
        "--exclude", "*.o",
        "--exclude", "*.gch",
        @pkgs,
    );
    chdir($cwd) unless $ctx->{dry_run};
}

# ----------------------------------------------------------------------
# {cdb_json}/payloads expands first. An absolute result is used as-is.
# A path with no placeholder is relative to the production root.
sub _payload_dir {
    my ($ctx, $cfg) = @_;
    my $rel = _strip($cfg->{cdb_payload_dir} // "");
    return "" if $rel eq "";
    require TaskLib;
    $rel = TaskLib::expand_ctx($cfg, $rel);
    die "prompt: cdb_payload_dir has an unset placeholder (got: $rel)\n"
        if $rel =~ /\{[A-Za-z0-9_]+\}/;
    return $rel if $rel =~ m{^/};
    die "prompt: cdb_payload_dir must not contain .. (got: $rel)\n"
        if $rel =~ m{(^|/)\.\.(/|$)};
    return "$ctx->{root}/$rel";
}

# ----------------------------------------------------------------------
# Production-area init: slurm dirs, githashes, payload dir, alignment ROOT, tar.
# Data product block dirs (mlzr/trirec/sort/{workdir}/{NNN}) are created on write.
sub prompt_init {
    my ($cfg, %opts) = @_;
    my $ctx = prompt_context($cfg, %opts);
    die "prompt: setup_basedir required in host overlay\n" if $ctx->{parent} eq "";
    die "prompt: prompt_workdir required in version config\n" if $ctx->{workdir} eq "";
    die "prompt: production root missing: $ctx->{root} (run ./prompt setup first)\n"
        unless $ctx->{dry_run} || -d $ctx->{root};

    _log("init production area $ctx->{root}");

    for my $stage (@{ $ctx->{slurm_stages} }) {
        make_path("$ctx->{root}/slurm/jobs/$stage/old")     unless $ctx->{dry_run};
        make_path("$ctx->{root}/slurm/storage1/$stage/old") unless $ctx->{dry_run};
        _log("slurm dirs: jobs/$stage storage1/$stage");
    }

    my $payload = _payload_dir($ctx, $cfg);
    if ($payload ne "") {
        _log("cdb payload dir: $payload");
        make_path($payload) unless $ctx->{dry_run};
    }

    _write_githashes($ctx, $cfg);
    _run_alignment($ctx, $cfg);
    _make_tar($ctx, $cfg);
    _log("init done");
}

# ----------------------------------------------------------------------
sub prompt_bootstrap {
    my ($cfg, %opts) = @_;
    prompt_setup($cfg, %opts);
    prompt_init($cfg, %opts);
}

# ----------------------------------------------------------------------
sub prompt_status {
    my ($cfg, %opts) = @_;
    my $ctx = prompt_context($cfg, %opts);
    my $mu3e = prompt_repo_dir($cfg, "mu3e");
    my $mlzr = prompt_repo_dir($cfg, "minalyzer");
    my $ana  = prompt_repo_dir($cfg, "mu3eana");
    my $dqm  = prompt_repo_dir($cfg, "dqm_pdf");
    my $exe  = "$mu3e/_build/mu3eSim/mu3eSim";
    my $man  = "$mlzr/_build/analyzer/minalyzer";
    my $pdfbin = _strip($cfg->{minalyzer_pdf_bin} // "_build/Minalyzer_pdf");
    my $pdfrun = _strip($cfg->{minalyzer_pdf_rundir} // "{mu3eana}");
    $pdfrun =~ s/\{mu3eana\}/$ana/g if $ana ne "";
    $pdfrun =~ s/\{dqm_pdf\}/$dqm/g if $dqm ne "";
    my $pdf  = ($pdfbin =~ m{^/}) ? $pdfbin
        : (($pdfrun ne "") ? "$pdfrun/$pdfbin" : $pdfbin);
    my $align = "$mu3e/run/" . _strip($cfg->{alignment_output} // "mu3e_alignment.root");
    my $tar  = "$ctx->{root}/slurm/$ctx->{workdir}.tar.gz";

    print(_prefix(), "status\n");
    print("  platform overlay:  ", ($cfg->{_host_overlay} // ""), "\n");
    print("  setup_basedir:     ", ($ctx->{parent} ne "" ? $ctx->{parent} : "(unset)"), "\n");
    print("  prompt_workdir:    ", ($ctx->{workdir} ne "" ? $ctx->{workdir} : "(unset)"), "\n");
    print("  production root:   ", ($ctx->{root} ne "" ? $ctx->{root} : "(unset)"),
        " (", (-d $ctx->{root} ? "present" : "missing"), ")\n");
    print("  data_dir:          ", ($ctx->{data_dir} ne "" ? $ctx->{data_dir} : "(unset)"), "\n");
    print("  year (open):       ", ($ctx->{year} ne "" ? $ctx->{year} : "(unset)"), "\n");
    print("  raw_input_base:    ", ($ctx->{raw_dir} ne "" ? $ctx->{raw_dir} : "(unset)"), "\n");
    print("  mlzr_dir:          $ctx->{mlzr_dir}\n") if $ctx->{mlzr_dir} ne "";
    print("  trirec_dir:        $ctx->{trirec_dir}\n") if $ctx->{trirec_dir} ne "";
    print("  sort_dir:          $ctx->{sort_dir}\n") if $ctx->{sort_dir} ne "";
    print("  anacomba_dir:      $ctx->{anacomba_dir}\n") if ($ctx->{anacomba_dir} // "") ne "";
    print("  vertex_dir:        $ctx->{vertex_dir}\n") if ($ctx->{vertex_dir} // "") ne "";
    print("  cdb_dbconn:        $ctx->{cdb_dbconn}\n");
    print("  cdb_GT:            $ctx->{cdb_GT}\n");
    print("  slurm_run:         $ctx->{slurm_run}\n");
    print("  slurm_queue:       $ctx->{slurm_queue}\n");
    print("  tar_packages:      ", join(" ", @{ $ctx->{tar_packages} }), "\n");
    print("  tar file:          $tar (", (-f $tar ? "present" : "missing"), ")\n");
    print("  mu3eSim:           ", ((-x $exe || -f $exe) ? "yes" : "no"), "  $exe\n");
    print("  minalyzer:         ", ((-x $man || -f $man) ? "yes" : "no"), "  $man\n");
    print("  minalyzer_pdf:     ", ((-x $pdf || -f $pdf) ? "yes" : "no"), "  $pdf\n")
        if $pdf ne "";
    print("  minalyzer_pdf cwd: $pdfrun\n") if $pdfrun ne "";
    my $fqrel = _strip($cfg->{fill_quality_pixels_bin} // "bin/fillQualityPixels");
    my $fqdir = _strip($cfg->{fill_quality_pixels_rundir} // "{mu3eanca}/run2025/analysis");
    my $anca0 = _strip($cfg->{mu3eanca} // "");
    $fqdir =~ s/\{mu3eanca\}/$anca0/g if $anca0 ne "";
    my $fqexe = ($fqrel =~ m{^/}) ? $fqrel : (($fqdir ne "") ? "$fqdir/$fqrel" : $fqrel);
    print("  fillQualityPixels: ", ((-x $fqexe || -f $fqexe) ? "yes" : "no"), "  $fqexe\n")
        if $fqexe ne "";
    my $fdrel = _strip($cfg->{fill_detector_quality_payloads_bin} //
        "bin/mkQualityPayloadsWithDetectorStatusJSON");
    my $fddir = _strip($cfg->{fill_detector_quality_payloads_rundir} //
        $cfg->{fill_quality_pixels_rundir} // "{mu3eanca}/run2026");
    $fddir =~ s/\{mu3eanca\}/$anca0/g if $anca0 ne "";
    my $fdexe = ($fdrel =~ m{^/}) ? $fdrel : (($fddir ne "") ? "$fddir/$fdrel" : $fdrel);
    print("  fillDetectorQualityPayloads: ", ((-x $fdexe || -f $fdexe) ? "yes" : "no"), "  $fdexe\n")
        if $fdexe ne "";
    print("  alignment ROOT:    $align (", (-f $align ? "present" : "missing"), ")\n");
    print("  githashes:         ",
        (-f "$ctx->{root}/githashes" ? "present" : "missing"), "\n");
    my $payload = _payload_dir($ctx, $cfg);
    print("  cdb payload dir:   ",
        ($payload ne "" ? "$payload (" . (-d $payload ? "present" : "missing") . ")"
                        : "(unset)"),
        "\n");

    require Setup;
    Setup::setup_status_config($cfg, %opts);
}

# ----------------------------------------------------------------------
# Remove per-run products. Timestamped logs in runs/XXXXX/*.log are kept.
sub _rm_path {
    my ($ctx, $path) = @_;
    return unless defined $path && $path ne "";
    return unless -e $path || -l $path;
    _log(($ctx->{dry_run} ? "would rm " : "rm ") . $path);
    return if $ctx->{dry_run};
    if (-l $path || !-d $path) {
        unlink($path) or warn "prompt: cannot unlink $path: $!\n";
        return;
    }
    remove_tree($path);
}

sub _rm_matching {
    my ($ctx, $dir, $re) = @_;
    return unless defined $dir && $dir ne "" && -d $dir;
    opendir my $dh, $dir or return;
    my @names = readdir $dh;
    closedir $dh;
    for my $f (@names) {
        next if $f eq "." || $f eq "..";
        next unless $f =~ $re;
        _rm_path($ctx, "$dir/$f");
    }
}

# linkSort / linkMlzr / linkCsv. For the current prompt_workdir (v09),
# each run file that this version does not have is symlinked to the same
# path in the highest older vNN that does have it.
#   sort: {data}/{year}/sort/vNN/{block}/runNNNNN-sorted.root
#         and runNNNNN-0xHH-sorted.root when an older version wrote one
#   mlzr: {data}/{year}/mlzr/vNN/{block}/dqm_histos_NNNNN.root
#   csv:  {setup_basedir}/vNN/mu3eanca/run2026/csv/pixelqualitylm-runN.csv
#         and validatepixelqualitylm-runN.csv
sub prompt_link {
    my ($cfg, %opts) = @_;
    my $kind = $opts{link_kind} // "";
    my %file_re = (
        sort => qr/^run\d+(?:-0x[0-9a-fA-F]+)?-sorted\.root$/,
        mlzr => qr/^dqm_histos_\d+\.root$/,
        csv  => qr/^(?:validate)?pixelqualitylm-run\d+\.csv$/,
    );
    die "prompt: link kind must be sort, mlzr, or csv\n" unless $file_re{$kind};

    my $ctx = prompt_context($cfg, %opts);
    my $wd = $ctx->{workdir} // "";
    die "prompt: prompt_workdir required (v09, ...)\n" if $wd eq "";
    die "prompt: prompt_workdir must look like v09 (got $wd)\n"
        unless $wd =~ /^v(\d+)$/;
    my $cur = 0 + $1;

    require TaskLib;
    require File::Spec;
    my %label = (sort => "linkSort", mlzr => "linkMlzr", csv => "linkCsv");
    my ($linked, $kept) = (0, 0);
    if ($kind eq "csv") {
        my $parent = $ctx->{parent} // "";
        die "prompt: setup_basedir unset\n" if $parent eq "";
        my $anca = "mu3eanca";
        for my $r (@{ $cfg->{setup_repos} // [] }) {
            next unless ref($r) eq "HASH" && ($r->{id} // "") eq "mu3eanca";
            my $w = _strip($r->{workdir} // "");
            $anca = $w if $w ne "";
        }
        my ($n, $k) = _link_version_tree(
            $ctx, $parent, $wd, $cur, $file_re{csv}, "$anca/run2026/csv");
        $linked += $n;
        $kept += $k;
    } else {
        my $template = _strip($cfg->{data_dir} // "");
        die "prompt: data_dir unset\n" if $template eq "";
        my $p = TaskLib::parse_run_years($cfg);
        my %years;
        $years{$p->{open}} = 1 if ($p->{open} // "") ne "";
        $years{$_->[1]} = 1 for @{ $p->{bounds} // [] };
        my @years = sort keys %years;
        die "prompt: no year in run_year (data_dir uses {year})\n"
            if !@years && $template =~ /\{year\}/;
        @years = ("") unless @years;
        for my $year (@years) {
            my $data = TaskLib::expand_year($template, $year);
            my ($n, $k) = _link_version_tree(
                $ctx, "$data/$kind", $wd, $cur, $file_re{$kind});
            $linked += $n;
            $kept += $k;
        }
    }
    _log("$label{$kind}: linked $linked, already present $kept");
}

# ----------------------------------------------------------------------
sub _link_version_tree {
    my ($ctx, $root, $wd, $cur, $re, $sub) = @_;
    $sub = "" unless defined $sub;
    unless (-d $root) {
        _log("link: no directory $root");
        return (0, 0);
    }
    opendir my $dh, $root or die "prompt: cannot read $root: $!\n";
    my @vers;
    for my $name (readdir $dh) {
        next unless $name =~ /^v(\d+)$/;
        my $n = 0 + $1;
        next unless $n < $cur && -d "$root/$name";
        push @vers, [ $n, $name ];
    }
    closedir $dh;
    @vers = sort { $b->[0] <=> $a->[0] } @vers;
    _log("link: $root $wd from "
        . (@vers ? join(",", map { $_->[1] } @vers) : "(no older version)"));

    # rel path block/file -> newest older version that has a real file
    my %best;
    for my $v (@vers) {
        my $vdir = "$root/$v->[1]";
        if ($sub ne "") {
            my $cdir = "$vdir/$sub";
            next unless -d $cdir;
            opendir my $fd, $cdir or next;
            my @files = grep { /$re/ && -f "$cdir/$_" } readdir $fd;
            closedir $fd;
            for my $file (@files) {
                my $rel = "$sub/$file";
                $best{$rel} = $v->[1] unless exists $best{$rel};
            }
            next;
        }
        opendir my $bd, $vdir or next;
        my @blocks = grep { /^\d+$/ && -d "$vdir/$_" } readdir $bd;
        closedir $bd;
        for my $block (@blocks) {
            my $bdir = "$vdir/$block";
            opendir my $fd, $bdir or next;
            my @files = grep { /$re/ && -f "$bdir/$_" } readdir $fd;
            closedir $fd;
            for my $file (@files) {
                my $rel = "$block/$file";
                $best{$rel} = $v->[1] unless exists $best{$rel};
            }
        }
    }

    my ($linked, $kept) = (0, 0);
    for my $rel (sort keys %best) {
        my $src = "$root/$best{$rel}/$rel";
        my $dst = "$root/$wd/$rel";
        if (-e $dst || -l $dst) {
            $kept++;
            next;
        }
        my $dir = $dst;
        $dir =~ s{/[^/]+$}{};
        my $relsrc = File::Spec->abs2rel($src, $dir);
        if ($ctx->{dry_run}) {
            _log("would link $dst -> $relsrc");
        } else {
            make_path($dir);
            symlink($relsrc, $dst)
                or die "prompt: cannot symlink $dst -> $relsrc: $!\n";
            _log("link $dst -> $relsrc");
        }
        $linked++;
    }
    return ($linked, $kept);
}

sub prompt_cleanup {
    my ($cfg, %opts) = @_;
    my @runs = @{ $opts{runs} // [] };
    die "prompt: cleanup needs run numbers (./prompt cleanup 9410)\n" unless @runs;

    my $ctx = prompt_context($cfg, %opts);
    require TaskLib;

    for my $raw (@runs) {
        die "prompt: bad run number '$raw'\n" unless $raw =~ /^\d+$/;
        my $run  = 0 + $raw;
        my $srun = sprintf("%05d", $run);
        my $block = TaskLib::block_dir($run);
        my $year = TaskLib::year_for_run($cfg, $run);
        my $data = TaskLib::expand_year(_strip($cfg->{data_dir} // ""), $year);
        my $wd   = $ctx->{workdir} // "";
        my $re   = qr/(?:^|[^0-9])0*$run(?:[^0-9]|$)/;

        _log("cleanup run $run (srun=$srun year=$year)"
            . ($ctx->{dry_run} ? " (dry-run)" : ""));

        for my $id ($run, $srun) {
            for my $stage (@{ $ctx->{slurm_stages} // [] }) {
                for my $kind (qw(jobs storage1)) {
                    _rm_path($ctx, "$ctx->{root}/slurm/$kind/$stage/$id");
                    _rm_path($ctx, "$ctx->{root}/slurm/$kind/$stage/old/$id");
                }
            }
        }

        if ($data ne "" && $wd ne "") {
            for my $prod (@{ $ctx->{data_products} // [qw(mlzr trirec sort)] }) {
                _rm_matching($ctx, "$data/$prod/$wd/$block", $re);
            }
        }

        my $ana = prompt_repo_dir($cfg, "mu3eana");
        my $dqm = prompt_repo_dir($cfg, "dqm_pdf");
        my $pdfdir = _strip($cfg->{minalyzer_pdf_rundir} // "{mu3eana}");
        $pdfdir =~ s/\{mu3eana\}/$ana/g if $ana ne "";
        $pdfdir =~ s/\{dqm_pdf\}/$dqm/g if $dqm ne "";
        _rm_matching($ctx, $pdfdir, $re) if $pdfdir ne "" && $pdfdir ne $ana;
        for my $sub (qw(output csv)) {
            _rm_matching($ctx, "$pdfdir/$sub", $re) if $pdfdir ne "";
        }
        _rm_matching($ctx, $ana, $re);
        my $fqdir = _strip($cfg->{fill_quality_pixels_rundir} // "{mu3eanca}/run2025/analysis");
        my $anca = _strip($cfg->{mu3eanca} // $ctx->{mu3eanca} // "");
        $fqdir =~ s/\{mu3eanca\}/$anca/g if $anca ne "";
        if ($fqdir ne "") {
            for my $sub (qw(csv payloads log)) {
                _rm_matching($ctx, "$fqdir/$sub", $re);
            }
        }
        my $pdfbin = _strip($cfg->{minalyzer_pdf_bin} // "");
        if ($pdfbin ne "" && $ana ne "") {
            require File::Basename;
            my $exedir = File::Basename::dirname(
                ($pdfbin =~ m{^/}) ? $pdfbin : "$ana/$pdfbin");
            _rm_matching($ctx, $exedir, $re) if $exedir ne $ana && $exedir ne $pdfdir;
        }

        my $rdir = "$ctx->{root}/runs/$srun";
        if (-d $rdir) {
            opendir my $dh, $rdir or die "prompt: cannot read $rdir: $!\n";
            my @names = readdir $dh;
            closedir $dh;
            for my $f (@names) {
                next if $f eq "." || $f eq "..";
                next if $f =~ /\.log$/;
                _rm_path($ctx, "$rdir/$f");
            }
        }
        _log("cleanup run $run done (logs in $rdir kept)");
    }
}

# ----------------------------------------------------------------------
sub prompt_list {
    my ($cfg) = @_;
    print(_prefix(), "config ", ($cfg->{_config_path} // ""), "\n");
    print("  host overlay: ", ($cfg->{_host_overlay} // ""),
        ((defined $cfg->{_host_overlay} && -f $cfg->{_host_overlay}) ? " (loaded)" : " (missing)"),
        "\n");
    print("  host setup_basedir: ", ($cfg->{_host_setup_basedir} // "(unset)"), "\n");
    print("  production root:    ", ($cfg->{setup_basedir} // "(unset)"), "\n");
    for my $key (sort keys %$cfg) {
        next if $key eq "setup_repos" || $key eq "relval_tasks"
            || $key eq "includes" || $key =~ /^_/;
        my $val = $cfg->{$key};
        next unless defined $val;
        if (ref($val) eq "ARRAY") {
            print("  $key: ", join(", ", @$val), "\n");
            next;
        }
        next if ref($val);
        print("  $key: $val\n");
    }
    require Pipeline;
    Pipeline::pipeline_print($cfg);

    my $repos = $cfg->{setup_repos} // [];
    print(_prefix(), "packages (", scalar(@$repos), ")\n");
    for my $r (@$repos) {
        my $co = $r->{branch} ne "" ? "branch=$r->{branch}" : "tag=$r->{tag}";
        print("  - id=$r->{id} $co workdir=$r->{workdir}"
            . " build=" . ($r->{build} ? "yes" : "no")
            . " relink=" . ($r->{relink} ? "yes" : "no")
            . "\n");
    }
}

1;
