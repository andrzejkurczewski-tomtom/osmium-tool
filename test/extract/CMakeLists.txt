#-----------------------------------------------------------------------------
#
#  CMake Config
#
#  Osmium Tool Tests - extract
#
#-----------------------------------------------------------------------------

function(check_extract _name _input _output _opts)
    check_output(extract ${_name} "extract --generator=test -f osm extract/${_input} ${_opts} -b 0,0,1.5,10" "extract/${_output}")
endfunction()

function(check_extract_cfg _name _input _output _opts)
    check_output(extract cfg_${_name} "extract --generator=test extract/${_input} ${_opts} -c ${CMAKE_CURRENT_SOURCE_DIR}/config.json" "extract/${_output}")
endfunction()

function(check_extract_opl _name _input _output _opts)
    check_output(extract ${_name} "extract --generator=test -f opl extract/${_input} ${_opts}" "extract/${_output}")
endfunction()


#-----------------------------------------------------------------------------

check_extract(clean                input1.osm output-clean.osm "--clean version --clean uid")

check_extract(simple               input1.osm output-simple.osm "-s simple --output-header=xml_josm_upload!")
check_extract(complete_ways        input1.osm output-complete-ways.osm "-s complete_ways")
check_extract(complete_ways_norels input1.osm output-complete-ways-norels.osm "-s complete_ways -S relations=false")
check_extract(smart_default        input1.osm output-smart.osm "-s smart")
check_extract(smart_mp             input1.osm output-smart.osm "-s smart -S types=multipolygon")
check_extract(smart_any            input1.osm output-smart.osm "-s smart -S types=any")
check_extract(smart_nonmp          input1.osm output-smart-nonmp.osm "-s smart -S types=x")

check_extract_cfg(simple           input1.osm output-simple.osm "-s simple --output-header=xml_josm_upload=false")

#-----------------------------------------------------------------------------

check_extract_opl(antimeridian-east-bbox antimeridian.opl output-antimeridian-east.opl "--bbox=160,60,180,80")
check_extract_opl(antimeridian-west-bbox antimeridian.opl output-antimeridian-west.opl "--bbox=-180,60,-160,80")
check_extract_opl(antimeridian-east-poly antimeridian.opl output-antimeridian-east.opl "--polygon=extract/polygon-russia-east.geojson")
check_extract_opl(antimeridian-west-poly antimeridian.opl output-antimeridian-west.opl "--polygon=extract/polygon-russia-west.geojson")
check_extract_opl(antimeridian-both-poly antimeridian.opl output-antimeridian-both.opl "--polygon=extract/polygon-russia-all.geojson")
check_extract_opl(antimeridian-reverse-poly antimeridian.opl output-antimeridian-both.opl "--polygon=extract/polygon-russia-reverse.geojson")

check_extract_opl(antimeridian-alaska-east-json w42394837.osm w42394837.opl "--polygon=extract/polygon-us-alaska.geojson")
check_extract_opl(antimeridian-alaska-west-json w46113981.osm w46113981.opl "--polygon=extract/polygon-us-alaska.geojson")
check_extract_opl(antimeridian-alaska-east-poly w42394837.osm w42394837.opl "--polygon=extract/polygon-us-alaska.poly")
check_extract_opl(antimeridian-alaska-west-poly w46113981.osm w46113981.opl "--polygon=extract/polygon-us-alaska.poly")

#-----------------------------------------------------------------------------
#
#  --write-counts: the .counts.json file written next to the output file
#  must match the reference. _input is relative to the test directory.
#
#-----------------------------------------------------------------------------

function(check_extract_counts _name _input _output_file _reference _opts)
    set(_tmpdir "${PROJECT_BINARY_DIR}/test/extract/counts_${_name}")
    check_output_file(extract counts_${_name} ${_tmpdir}
                      "extract --generator=test ${_input} ${_opts} --write-counts -o ${_tmpdir}/${_output_file}"
                      "${_tmpdir}/${_output_file}.counts.json"
                      "extract/${_reference}")
endfunction()

function(check_extract_counts_cfg _name _output_file _reference)
    set(_tmpdir "${PROJECT_BINARY_DIR}/test/extract/counts_cfg_${_name}")
    check_output_file(extract counts_cfg_${_name} ${_tmpdir}
                      "extract --generator=test extract/input1.osm --write-counts -c ${CMAKE_CURRENT_SOURCE_DIR}/config-counts.json -d ${_tmpdir}"
                      "${_tmpdir}/${_output_file}.counts.json"
                      "extract/${_reference}")
endfunction()

# -b/-o path with the default strategy
check_extract_counts(complete_ways extract/input1.osm    out.osm counts-complete-ways.json "-b 0,0,1.5,10")

# every object version is counted, not every object
check_extract_counts(history       time-filter/input.osh out.osh counts-history.json       "-b 0.5,0.5,1.5,1.5 -H")

# the fork strategies select ways by their first node; for this bbox that changes the counts (upstream strategies: 6/2/3)
check_extract_counts(complete_ways_first_node extract/input1.osm out.osm counts-complete-ways-first-node.json "-b 1.5,2.5,3,10 -s complete_ways_by_first_node_and_tags")
check_extract_counts(smart_first_node         extract/input1.osm out.osm counts-smart-first-node.json         "-b 1.5,2.5,3,10 -s smart_by_first_node_and_tags")

# -c/-d path with two extracts in one run; their counts differ, so each extract has its own counter
check_extract_counts_cfg(a a.osm     counts-complete-ways.json)
check_extract_counts_cfg(b b.osm.pbf counts-cfg-b.json)

# no place for a counts file when writing to STDOUT: rejected in setup() for -b, per extract for a config file
do_test(extract-counts_stdout     "osmium extract --write-counts -b 0,0,1.5,10 -f osm ${CMAKE_SOURCE_DIR}/test/extract/input1.osm" "Can not use --write-counts when writing to STDOUT")
do_test(extract-counts_cfg_stdout "osmium extract --write-counts -c ${CMAKE_CURRENT_SOURCE_DIR}/config-counts-stdout.json ${CMAKE_SOURCE_DIR}/test/extract/input1.osm" "In extract 1: Can not use --write-counts when writing to STDOUT")

#-----------------------------------------------------------------------------
