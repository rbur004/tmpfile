# frozen_string_literal: true

require "test_helper"
require 'time'

class TestTmpfile < Minitest::Test
  def test_that_it_has_a_version_number
    refute_nil ::TmpFileMod::VERSION
  end

  def test_file_create
    test_data = gen_test_data
    tmp_filename = "/tmp/tmp_test_delete_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    response_data = file_create_retrieve(file: tmp_filename, test_data: test_data)
    assert_equal test_data, response_data
    # File shouldn't exist. It should have been created without an entry in the file system.
    refute_path_exists(tmp_filename)
  end

  def test_file_create_unlink
    test_data = gen_test_data
    tmp_filename = "/tmp/tmp_test_delete_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    response_data = file_create_retrieve(file: tmp_filename, test_data: test_data)
    assert_equal test_data, response_data
    # File shouldn't exist. It should have been created without an entry in the file system.
    refute_path_exists(tmp_filename)
  end

  # Create Tempfile that is no deleted on close
  def test_file_new_create_retain
    test_data = gen_test_data
    tmp_filename = "/tmp/tmp_new_test_create_retain_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    fp = TmpFileMod::TmpFile.new(tmp_filename, 'w+', unlink: :no)
    refute fp.unlink?
    fp.close
    assert_path_exists(tmp_filename)
    File.unlink(tmp_filename)
  end

  # Create Tmpfile with unlink on close
  def test_file_new_create_unlink
    test_data = gen_test_data
    tmp_filename = "/tmp/tmp_test_new_create_unlink_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    fp = TmpFileMod::TmpFile.new(tmp_filename, 'w+', unlink: :auto)
    assert fp.unlink?
    fp.close
    refute_path_exists(tmp_filename)
  end

  # Expect exception
  def test_bad_unlink
    test_data = gen_test_data
    tmp_filename = "/tmp/tmp_test_new_create_bad_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    assert_raises(ArgumentError) do
      fp = TmpFileMod::TmpFile.new(tmp_filename, 'w+', unlink: :bad)
      fp.close
    end
  end


  # Create Tmpfile and unlink immediately, so there is no file system entry
  def test_file_new_create_unlink_now
    test_data = gen_test_data
    tmp_filename = "/tmp/tmp_test_new_create_unlink_now_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    fp = TmpFileMod::TmpFile.new(tmp_filename, 'w+', unlink: :now)
    assert fp.unlinked?
    refute_path_exists(tmp_filename)
    fp.close
  end

  def test_byte_operations
    tmp_filename = "/tmp/tmp_test_byteops_#{Time.new.strftime("%Y%m%d%H%M%S")}"
    TmpFileMod::TmpFile.open(tmp_filename, 'w+') do |fd|
      # file will be deleted
      # fd.no_unlink
      # Write the test data to the file
      [ 1,2,3,4,5,"6"].each { |v| fd.putc v }
      fd.rewind
      count = 0
      while( (v = fd.getc) != nil )
        count += 1
        # String "6" will save as Byte = 0x36
        assert_equal count == 6 ? 0x36 : count, v
      end
      assert fd.eof? # We just read to the EOF
      fd.seek # No arguments, so the 1st byte (i.e. index 0)
      assert_equal 0, fd.ftell # Expect file pointer to be 0
      assert_equal 1, fd.getc
      fd.seek(2) # Seek value has 0 orgin, so the 3rd byte
      assert_equal 2, fd.ftell # Expect file pointer to be 2
      assert_equal 3, fd.getc
      fd.seek_end # Seek value has 0 orgin, so the 6th byte
      assert_equal 6, fd.ftell # Expect file pointer to be 6
      refute fd.eof? # Seeking EOF eplicity clears the EOF flag.
      fd.putc(0x07) # Write a new byte.
      # Note. If we used puts, then we would also get a '\n'
      assert_equal 7, fd.ftell # Expect file pointer to be 7
      fd.seek(-1, IO::SEEK_CUR) # Go back 1 byte from EOF, so the 7th byte
      assert_equal 6, fd.ftell # Expect file pointer to be 6
      assert_equal 7, fd.getc
      fd.rewind(1) # Go back 1 byte, so the 7th byte again
      assert_equal 6, fd.ftell # Expect file pointer to be 6
      assert_equal 7, fd.getc
    end
  end

  private def gen_test_data
    return <<~TXT
      Hello World #{Time.now}
      Another
      Line
    TXT
  end

  private def file_create_retrieve(file:, test_data:, unlink: true)
    response_data = String.new
    # Create the temp file
    TmpFileMod::TmpFile.open(file, 'w+') do |fd|
      # The test file will not be deleted.
      # The default is to create a file that is unlinked
      # i.e. it will not show up in the file system.
      fd.no_unlink unless unlink
      # Write the test data to the file
      test_data.each_line { |l| fd.puts l }
      # Reset the pointer to the start of the file
      fd.rewind
      # Read back what we just wrote.
      fd.each_line { |l| response_data << l }
    end
    # Return the reread copy of the test data
    return response_data
  end
end
